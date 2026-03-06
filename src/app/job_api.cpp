#include "job_api.h"

#include "json/minijson.h"
#include "sim/simulator.h"

#include <cstdint>
#include <cstdlib>
#include <cmath>
#include <mutex>
#include <stdexcept>
#include <string>
#include <unordered_map>

#if defined(_WIN32)
#include <windows.h>
#include <winhttp.h>
#endif

namespace scsp::app {

namespace {

GuiEphemeris toGuiEphemeris(const scsp::sim::SimResult& simResult) {
    GuiEphemeris guiEph;
    guiEph.reserve(simResult.eph.size());
    for (const auto& [satName, samples] : simResult.eph) {
        auto& out = guiEph[satName];
        out.reserve(samples.size());
        for (const auto& sample : samples) {
            out.push_back(GuiEphemerisSample{
                sample.t_sec,
                {sample.eci.r_m.x, sample.eci.r_m.y, sample.eci.r_m.z},
                {sample.eci.v_mps.x, sample.eci.v_mps.y, sample.eci.v_mps.z}});
        }
    }
    return guiEph;
}

scsp::json::Value scenarioToJson(const Scenario& s) {
    using scsp::json::Array;
    using scsp::json::Object;
    using scsp::json::Value;

    Value j(Object{});
    j["epoch_utc"] = s.epoch_utc;
    j["duration_sec"] = s.duration_sec;
    j["step_sec"] = s.step_sec;

    j["satellites"] = Array{};
    for (const auto& sat : s.satellites) {
        Object o;
        o["name"] = sat.name;
        if (sat.use_sgp4) {
            o["kind"] = "tle";
            o["line1"] = sat.tle.line1;
            o["line2"] = sat.tle.line2;
        } else {
            o["kind"] = "eci";
            o["r_m"] = Array{Value(sat.initial.r_m.x), Value(sat.initial.r_m.y), Value(sat.initial.r_m.z)};
            o["v_mps"] = Array{Value(sat.initial.v_mps.x), Value(sat.initial.v_mps.y), Value(sat.initial.v_mps.z)};
        }
        j["satellites"].as_array().push_back(Value(std::move(o)));
    }

    j["constellations"] = Array{};
    for (const auto& c : s.constellations) {
        Object o;
        o["name"] = c.name;
        o["type"] = "walker_delta";
        o["planes"] = c.planes;
        o["sats_per_plane"] = c.sats_per_plane;
        o["phasing"] = c.phasing;
        o["altitude_m"] = c.altitude_m;
        o["inclination_deg"] = c.inclination_deg;
        o["mean_anomaly0_deg"] = c.mean_anomaly0_deg;
        o["raan0_deg"] = c.raan0_deg;
        j["constellations"].as_array().push_back(Value(std::move(o)));
    }

    j["ground_targets"] = Array{};
    for (const auto& g : s.ground_targets) {
        Object o;
        o["name"] = g.name;
        o["lat_deg"] = g.lat_deg;
        o["lon_deg"] = g.lon_deg;
        o["alt_m"] = g.alt_m;
        j["ground_targets"].as_array().push_back(Value(std::move(o)));
    }

    j["analysis"] = Value(Object{});
    j["analysis"]["min_elevation_deg"] = s.min_elevation_deg;
    j["analysis"]["grid"] = Value(Object{});
    j["analysis"]["grid"]["n_lat"] = s.grid.n_lat;
    j["analysis"]["grid"]["n_lon"] = s.grid.n_lon;
    j["analysis"]["grid"]["lat_min"] = s.grid.lat_min;
    j["analysis"]["grid"]["lat_max"] = s.grid.lat_max;
    j["analysis"]["grid"]["lon_min"] = s.grid.lon_min;
    j["analysis"]["grid"]["lon_max"] = s.grid.lon_max;

    j["maneuvers"] = Array{};
    for (const auto& m : s.maneuvers) {
        Object o;
        o["sat_name"] = m.sat_name;
        o["time_sec"] = m.time_sec;
        o["type"] = m.type;
        o["dv_mps"] = Value(Array{Value(m.dv_mps[0]), Value(m.dv_mps[1]), Value(m.dv_mps[2])});
        o["duration_sec"] = m.duration_sec;
        j["maneuvers"].as_array().push_back(Value(std::move(o)));
    }

    return j;
}

JobState parseState(const std::string& state) {
    if (state == "queued") {
        return JobState::Queued;
    }
    if (state == "running") {
        return JobState::Running;
    }
    if (state == "succeeded") {
        return JobState::Succeeded;
    }
    if (state == "failed") {
        return JobState::Failed;
    }
    throw std::runtime_error("Unknown job state: " + state);
}

class InProcessJobApi final : public IJobApi {
public:
    std::string submit(const Scenario& scenario) override {
        const auto jobId = nextJobId();
        {
            std::lock_guard<std::mutex> lock(mu_);
            jobs_[jobId].status = JobStatusInfo{jobId, JobState::Running, ""};
        }

        try {
            if (scenario.satellites.empty()) {
                throw std::runtime_error("No satellites in loaded scenario.");
            }

            scsp::sim::SimConfig simConfig;
            simConfig.epoch_unix = 0;
            simConfig.duration_sec = scenario.duration_sec;
            simConfig.step_sec = scenario.step_sec;
            simConfig.threads = 4;
            simConfig.model = scsp::DynamicsModelType::J2;

            std::unordered_map<std::string, std::vector<scsp::ManeuverEvent>> maneuversBySat;
            for (const auto& event : scenario.maneuvers) {
                maneuversBySat[event.sat_name].push_back(event);
            }

            const auto simResult = scsp::sim::run_simulation(
                simConfig,
                scenario.satellites,
                maneuversBySat);

            JobRecord record;
            record.status = JobStatusInfo{jobId, JobState::Succeeded, ""};
            record.artifacts.ephemeris = toGuiEphemeris(simResult);
            {
                std::lock_guard<std::mutex> lock(mu_);
                jobs_[jobId] = std::move(record);
            }
        } catch (const std::exception& e) {
            std::lock_guard<std::mutex> lock(mu_);
            jobs_[jobId].status = JobStatusInfo{jobId, JobState::Failed, e.what()};
        }

        return jobId;
    }

    JobStatusInfo status(const std::string& jobId) const override {
        std::lock_guard<std::mutex> lock(mu_);
        return findJob(jobId).status;
    }

    JobArtifacts artifacts(const std::string& jobId) const override {
        std::lock_guard<std::mutex> lock(mu_);
        const auto& job = findJob(jobId);
        if (job.status.state != JobState::Succeeded) {
            throw std::runtime_error("Job is not completed successfully.");
        }
        return job.artifacts;
    }

private:
    struct JobRecord {
        JobStatusInfo status;
        JobArtifacts artifacts;
    };

    const JobRecord& findJob(const std::string& jobId) const {
        const auto it = jobs_.find(jobId);
        if (it == jobs_.end()) {
            throw std::runtime_error("Job not found: " + jobId);
        }
        return it->second;
    }

    std::string nextJobId() {
        return "job-" + std::to_string(++seq_);
    }

    mutable std::mutex mu_;
    std::unordered_map<std::string, JobRecord> jobs_;
    std::uint64_t seq_ = 0;
};

class MockJobApi final : public IJobApi {
public:
    std::string submit(const Scenario& scenario) override {
        const auto jobId = nextJobId();
        MockJobRecord rec;
        if (scenario.satellites.empty()) {
            rec.status = JobStatusInfo{jobId, JobState::Failed, "No satellites in loaded scenario."};
        } else {
            rec.status = JobStatusInfo{jobId, JobState::Queued, ""};
            rec.artifacts = buildArtifacts(scenario);
        }

        std::lock_guard<std::mutex> lock(mu_);
        jobs_[jobId] = std::move(rec);
        return jobId;
    }

    JobStatusInfo status(const std::string& jobId) const override {
        std::lock_guard<std::mutex> lock(mu_);
        auto& rec = findJob(jobId);
        if (rec.status.state == JobState::Queued) {
            rec.status.state = JobState::Running;
        } else if (rec.status.state == JobState::Running) {
            ++rec.pollCount;
            if (rec.pollCount >= 2) {
                rec.status.state = JobState::Succeeded;
            }
        }
        return rec.status;
    }

    JobArtifacts artifacts(const std::string& jobId) const override {
        std::lock_guard<std::mutex> lock(mu_);
        const auto& rec = findJob(jobId);
        if (rec.status.state != JobState::Succeeded) {
            throw std::runtime_error("Job is not completed successfully.");
        }
        return rec.artifacts;
    }

private:
    struct MockJobRecord {
        JobStatusInfo status;
        JobArtifacts artifacts;
        int pollCount = 0;
    };

    static JobArtifacts buildArtifacts(const Scenario& scenario) {
        JobArtifacts out;
        out.files.push_back("mock://ephemeris.json");
        constexpr double dt = 60.0;
        constexpr int steps = 10;
        constexpr double radius = 7.0e6;

        for (size_t i = 0; i < scenario.satellites.size(); ++i) {
            const auto& sat = scenario.satellites[i];
            auto& samples = out.ephemeris[sat.name];
            samples.reserve(static_cast<size_t>(steps));
            for (int k = 0; k < steps; ++k) {
                const double t = dt * static_cast<double>(k);
                const double phase = static_cast<double>(i) * 0.7;
                const double a = 0.0011 * t + phase;
                const double x = radius * std::cos(a);
                const double y = radius * std::sin(a);
                samples.push_back(GuiEphemerisSample{
                    t,
                    {x, y, 0.0},
                    {-radius * 0.0011 * std::sin(a), radius * 0.0011 * std::cos(a), 0.0}
                });
            }
        }
        return out;
    }

    MockJobRecord& findJob(const std::string& jobId) const {
        const auto it = jobs_.find(jobId);
        if (it == jobs_.end()) {
            throw std::runtime_error("Job not found: " + jobId);
        }
        return it->second;
    }

    std::string nextJobId() {
        return "mock-job-" + std::to_string(++seq_);
    }

    mutable std::mutex mu_;
    mutable std::unordered_map<std::string, MockJobRecord> jobs_;
    std::uint64_t seq_ = 0;
};

#if defined(_WIN32)

struct Endpoint {
    bool secure = false;
    std::string host = "127.0.0.1";
    std::uint16_t port = 18080;
    std::string basePath;
};

struct HttpResponse {
    int status = 0;
    std::string body;
};

std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) {
        return std::wstring();
    }
    const int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (len <= 0) {
        throw std::runtime_error("Failed to convert UTF-8 to wide string.");
    }
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, out.data(), len);
    out.resize(static_cast<size_t>(len - 1));
    return out;
}

Endpoint parseBaseUrl() {
    Endpoint ep;
    const char* env = std::getenv("SCSP_JOB_API_BASE_URL");
    std::string url = env != nullptr ? std::string(env) : std::string("http://127.0.0.1:18080");

    const std::string http = "http://";
    const std::string https = "https://";
    if (url.rfind(http, 0) == 0) {
        ep.secure = false;
        url = url.substr(http.size());
    } else if (url.rfind(https, 0) == 0) {
        ep.secure = true;
        url = url.substr(https.size());
    } else {
        throw std::runtime_error("SCSP_JOB_API_BASE_URL must start with http:// or https://");
    }

    const auto slash = url.find('/');
    const std::string hostPort = slash == std::string::npos ? url : url.substr(0, slash);
    ep.basePath = slash == std::string::npos ? std::string() : url.substr(slash);

    const auto colon = hostPort.rfind(':');
    if (colon == std::string::npos) {
        ep.host = hostPort;
        ep.port = ep.secure ? 443 : 80;
    } else {
        ep.host = hostPort.substr(0, colon);
        const auto portStr = hostPort.substr(colon + 1);
        if (portStr.empty()) {
            throw std::runtime_error("Invalid port in SCSP_JOB_API_BASE_URL");
        }
        ep.port = static_cast<std::uint16_t>(std::stoi(portStr));
    }

    if (!ep.basePath.empty() && ep.basePath.back() == '/') {
        ep.basePath.pop_back();
    }
    return ep;
}

std::string joinPath(const std::string& basePath, const std::string& path) {
    if (path.empty() || path.front() != '/') {
        throw std::runtime_error("Request path must start with '/'.");
    }
    if (basePath.empty()) {
        return path;
    }
    return basePath + path;
}

class InternetHandle {
public:
    explicit InternetHandle(HINTERNET handle) : handle_(handle) {}
    ~InternetHandle() {
        if (handle_ != nullptr) {
            WinHttpCloseHandle(handle_);
        }
    }
    InternetHandle(const InternetHandle&) = delete;
    InternetHandle& operator=(const InternetHandle&) = delete;
    InternetHandle(InternetHandle&& other) noexcept : handle_(other.handle_) { other.handle_ = nullptr; }
    InternetHandle& operator=(InternetHandle&& other) noexcept {
        if (this != &other) {
            if (handle_ != nullptr) {
                WinHttpCloseHandle(handle_);
            }
            handle_ = other.handle_;
            other.handle_ = nullptr;
        }
        return *this;
    }
    HINTERNET get() const { return handle_; }
    explicit operator bool() const { return handle_ != nullptr; }

private:
    HINTERNET handle_ = nullptr;
};

HttpResponse request(const Endpoint& ep, const std::string& method, const std::string& path, const std::string& body) {
    InternetHandle session(WinHttpOpen(L"SCSP/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
                                       WINHTTP_NO_PROXY_BYPASS, 0));
    if (!session) {
        throw std::runtime_error("WinHttpOpen failed.");
    }

    const auto hostW = utf8ToWide(ep.host);
    InternetHandle connect(WinHttpConnect(session.get(), hostW.c_str(), ep.port, 0));
    if (!connect) {
        throw std::runtime_error("WinHttpConnect failed.");
    }

    const auto fullPathW = utf8ToWide(joinPath(ep.basePath, path));
    const auto methodW = utf8ToWide(method);
    const DWORD flags = ep.secure ? WINHTTP_FLAG_SECURE : 0;
    InternetHandle req(WinHttpOpenRequest(connect.get(), methodW.c_str(), fullPathW.c_str(), nullptr, WINHTTP_NO_REFERER,
                                          WINHTTP_DEFAULT_ACCEPT_TYPES, flags));
    if (!req) {
        throw std::runtime_error("WinHttpOpenRequest failed.");
    }

    const wchar_t* headers = L"Content-Type: application/json\r\n";
    LPVOID optional = body.empty() ? WINHTTP_NO_REQUEST_DATA : const_cast<char*>(body.data());
    DWORD optionalLen = body.empty() ? 0U : static_cast<DWORD>(body.size());

    if (!WinHttpSendRequest(req.get(), headers, static_cast<DWORD>(-1L), optional, optionalLen, optionalLen, 0)) {
        throw std::runtime_error("WinHttpSendRequest failed.");
    }
    if (!WinHttpReceiveResponse(req.get(), nullptr)) {
        throw std::runtime_error("WinHttpReceiveResponse failed.");
    }

    DWORD statusCode = 0;
    DWORD statusSize = sizeof(statusCode);
    if (!WinHttpQueryHeaders(req.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                             &statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX)) {
        throw std::runtime_error("WinHttpQueryHeaders failed.");
    }

    std::string responseBody;
    for (;;) {
        DWORD avail = 0;
        if (!WinHttpQueryDataAvailable(req.get(), &avail)) {
            throw std::runtime_error("WinHttpQueryDataAvailable failed.");
        }
        if (avail == 0) {
            break;
        }
        std::string chunk(static_cast<size_t>(avail), '\0');
        DWORD read = 0;
        if (!WinHttpReadData(req.get(), chunk.data(), avail, &read)) {
            throw std::runtime_error("WinHttpReadData failed.");
        }
        chunk.resize(static_cast<size_t>(read));
        responseBody.append(chunk);
    }

    return HttpResponse{static_cast<int>(statusCode), responseBody};
}

class HttpJobApi final : public IJobApi {
public:
    HttpJobApi()
        : endpoint_(parseBaseUrl()) {}

    std::string submit(const Scenario& scenario) override {
        auto reqBody = scenarioToJson(scenario).dump(0);
        const auto res = request(endpoint_, "POST", "/jobs", reqBody);
        if (res.status >= 400) {
            throw std::runtime_error("POST /jobs failed (" + std::to_string(res.status) + "): " + res.body);
        }
        const auto j = scsp::json::Value::parse(res.body);
        const auto id = j.value_string("id", "");
        if (id.empty()) {
            throw std::runtime_error("POST /jobs response missing id.");
        }
        return id;
    }

    JobStatusInfo status(const std::string& jobId) const override {
        const auto res = request(endpoint_, "GET", "/jobs/" + jobId, "");
        if (res.status >= 400) {
            throw std::runtime_error("GET /jobs/{id} failed (" + std::to_string(res.status) + "): " + res.body);
        }
        const auto j = scsp::json::Value::parse(res.body);
        JobStatusInfo out;
        out.id = j.value_string("id", jobId);
        out.state = parseState(j.value_string("state", "queued"));
        out.error = j.value_string("error", "");
        return out;
    }

    JobArtifacts artifacts(const std::string& jobId) const override {
        const auto res = request(endpoint_, "GET", "/jobs/" + jobId + "/artifacts", "");
        if (res.status >= 400) {
            throw std::runtime_error("GET /jobs/{id}/artifacts failed (" + std::to_string(res.status) + "): " + res.body);
        }

        const auto j = scsp::json::Value::parse(res.body);
        JobArtifacts out;
        if (j.contains("files") && j["files"].is_array()) {
            for (const auto& v : j["files"].as_array()) {
                if (v.is_string()) {
                    out.files.push_back(v.as_string());
                }
            }
        }

        if (j.contains("ephemeris") && j["ephemeris"].is_object()) {
            for (const auto& [sat, arr] : j["ephemeris"].as_object()) {
                if (!arr.is_array()) {
                    continue;
                }
                auto& samples = out.ephemeris[sat];
                samples.reserve(arr.as_array().size());
                for (const auto& sample : arr.as_array()) {
                    if (!sample.is_object()) {
                        continue;
                    }
                    GuiEphemerisSample s;
                    s.t_sec = sample.value_number("t_sec", 0.0);
                    if (sample.contains("position_m") && sample["position_m"].is_object()) {
                        const auto& p = sample["position_m"];
                        s.position_m.x = p.value_number("x", 0.0);
                        s.position_m.y = p.value_number("y", 0.0);
                        s.position_m.z = p.value_number("z", 0.0);
                    }
                    if (sample.contains("velocity_mps") && sample["velocity_mps"].is_object()) {
                        const auto& v = sample["velocity_mps"];
                        s.velocity_mps.x = v.value_number("x", 0.0);
                        s.velocity_mps.y = v.value_number("y", 0.0);
                        s.velocity_mps.z = v.value_number("z", 0.0);
                    }
                    samples.push_back(s);
                }
            }
        }

        return out;
    }

private:
    Endpoint endpoint_;
};

#else

class HttpJobApi final : public IJobApi {
public:
    std::string submit(const Scenario&) override {
        throw std::runtime_error("HttpJobApi is only implemented on Windows in this build.");
    }
    JobStatusInfo status(const std::string&) const override {
        throw std::runtime_error("HttpJobApi is only implemented on Windows in this build.");
    }
    JobArtifacts artifacts(const std::string&) const override {
        throw std::runtime_error("HttpJobApi is only implemented on Windows in this build.");
    }
};

#endif

} // namespace

std::unique_ptr<IJobApi> createInProcessJobApi() {
    return std::make_unique<InProcessJobApi>();
}

std::unique_ptr<IJobApi> createHttpJobApi() {
    return std::make_unique<HttpJobApi>();
}

std::unique_ptr<IJobApi> createMockJobApi() {
    return std::make_unique<MockJobApi>();
}

} // namespace scsp::app
