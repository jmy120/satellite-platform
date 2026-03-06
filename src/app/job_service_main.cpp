#include "app/gui_dto.h"
#include "app/scenario_loader.h"
#include "core/constants.h"
#include "core/orbit.h"
#include "json/minijson.h"
#include "sim/simulator.h"

#include <algorithm>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "Ws2_32.lib")
#endif

namespace scsp::app {

namespace detail {

using scsp::json::Array;
using scsp::json::Object;
using scsp::json::Value;

enum class JobState {
    Queued,
    Running,
    Succeeded,
    Failed
};

struct JobStatusInfo {
    std::string id;
    JobState state = JobState::Queued;
    std::string error;
};

struct JobArtifacts {
    std::vector<std::string> files;
    GuiEphemeris ephemeris;
};

struct JobRecord {
    JobStatusInfo status;
    JobArtifacts artifacts;
};

std::string toStateString(JobState s) {
    switch (s) {
    case JobState::Queued:
        return "queued";
    case JobState::Running:
        return "running";
    case JobState::Succeeded:
        return "succeeded";
    case JobState::Failed:
        return "failed";
    }
    return "failed";
}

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

class JobManager {
public:
    JobManager() {
        worker_ = std::thread([this]() { this->workerLoop(); });
    }

    ~JobManager() {
        {
            std::lock_guard<std::mutex> lock(mu_);
            stop_ = true;
        }
        cv_.notify_all();
        if (worker_.joinable()) {
            worker_.join();
        }
    }

    std::string submit(const Scenario& scenario) {
        const auto id = "job-" + std::to_string(++seq_);
        {
            std::lock_guard<std::mutex> lock(mu_);
            jobs_[id].status = JobStatusInfo{id, JobState::Queued, ""};
            queue_.push(PendingJob{id, scenario});
        }
        cv_.notify_one();
        return id;
    }

    JobStatusInfo status(const std::string& id) const {
        std::lock_guard<std::mutex> lock(mu_);
        const auto it = jobs_.find(id);
        if (it == jobs_.end()) {
            throw std::runtime_error("Job not found: " + id);
        }
        return it->second.status;
    }

    JobArtifacts artifacts(const std::string& id) const {
        std::lock_guard<std::mutex> lock(mu_);
        const auto it = jobs_.find(id);
        if (it == jobs_.end()) {
            throw std::runtime_error("Job not found: " + id);
        }
        if (it->second.status.state != JobState::Succeeded) {
            throw std::runtime_error("Job not completed successfully.");
        }
        return it->second.artifacts;
    }

private:
    struct PendingJob {
        std::string id;
        Scenario scenario;
    };

    void workerLoop() {
        for (;;) {
            PendingJob job;
            {
                std::unique_lock<std::mutex> lock(mu_);
                cv_.wait(lock, [this]() { return stop_ || !queue_.empty(); });
                if (stop_ && queue_.empty()) {
                    return;
                }
                job = std::move(queue_.front());
                queue_.pop();
                jobs_[job.id].status = JobStatusInfo{job.id, JobState::Running, ""};
            }
            execute(job.id, job.scenario);
        }
    }

    void execute(const std::string& id, const Scenario& scenario) {
        try {
            if (scenario.satellites.empty()) {
                throw std::runtime_error("No satellites in scenario.");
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

            const auto simResult = scsp::sim::run_simulation(simConfig, scenario.satellites, maneuversBySat);
            JobRecord rec;
            rec.status = JobStatusInfo{id, JobState::Succeeded, ""};
            rec.artifacts.ephemeris = toGuiEphemeris(simResult);
            std::lock_guard<std::mutex> lock(mu_);
            jobs_[id] = std::move(rec);
        } catch (const std::exception& e) {
            std::lock_guard<std::mutex> lock(mu_);
            jobs_[id].status = JobStatusInfo{id, JobState::Failed, e.what()};
        }
    }

    mutable std::mutex mu_;
    std::condition_variable cv_;
    std::queue<PendingJob> queue_;
    std::unordered_map<std::string, JobRecord> jobs_;
    std::uint64_t seq_ = 0;
    bool stop_ = false;
    std::thread worker_;
};

double arrNum(const Value& arr, size_t idx, double def = 0.0) {
    if (!arr.is_array() || idx >= arr.as_array().size() || !arr[idx].is_number()) {
        return def;
    }
    return arr[idx].as_number();
}

void appendConstellations(Scenario& s, const Value& root) {
    if (!root.contains("constellations") || !root["constellations"].is_array()) {
        return;
    }
    for (const auto& cc : root["constellations"].as_array()) {
        if (!cc.is_object()) {
            continue;
        }
        const std::string type = cc.value_string("type", "");
        if (type != "walker_delta") {
            continue;
        }
        scsp::WalkerDeltaConfig w;
        w.name = cc.value_string("name", "walker");
        w.planes = cc.value_int("planes", 1);
        w.sats_per_plane = cc.value_int("sats_per_plane", 1);
        w.phasing = cc.value_int("phasing", 0);
        w.altitude_m = cc.value_number("altitude_m", 550000.0);
        w.inclination_deg = cc.value_number("inclination_deg", 53.0);
        w.mean_anomaly0_deg = cc.value_number("mean_anomaly0_deg", 0.0);
        w.raan0_deg = cc.value_number("raan0_deg", 0.0);
        s.constellations.push_back(w);

        auto sats = scsp::orbit::generate_walker_delta(w, scsp::constants::MU_EARTH, scsp::constants::WGS84_A);
        for (auto& [name, st] : sats) {
            scsp::sim::Satellite sat;
            sat.name = name;
            sat.initial = st;
            sat.use_sgp4 = false;
            s.satellites.push_back(sat);
        }
    }
}

Scenario scenarioFromJson(const Value& root) {
    if (!root.is_object()) {
        throw std::runtime_error("Scenario payload must be a JSON object.");
    }

    Scenario s;
    s.epoch_utc = root.value_string("epoch_utc", s.epoch_utc);
    s.duration_sec = root.value_number("duration_sec", s.duration_sec);
    s.step_sec = root.value_number("step_sec", s.step_sec);

    if (root.contains("analysis") && root["analysis"].is_object()) {
        const auto& a = root["analysis"];
        s.min_elevation_deg = a.value_number("min_elevation_deg", s.min_elevation_deg);
        if (a.contains("grid") && a["grid"].is_object()) {
            const auto& g = a["grid"];
            s.grid.n_lat = g.value_int("n_lat", s.grid.n_lat);
            s.grid.n_lon = g.value_int("n_lon", s.grid.n_lon);
            s.grid.lat_min = g.value_number("lat_min", s.grid.lat_min);
            s.grid.lat_max = g.value_number("lat_max", s.grid.lat_max);
            s.grid.lon_min = g.value_number("lon_min", s.grid.lon_min);
            s.grid.lon_max = g.value_number("lon_max", s.grid.lon_max);
        }
    }

    if (root.contains("ground_targets") && root["ground_targets"].is_array()) {
        for (const auto& gt : root["ground_targets"].as_array()) {
            if (!gt.is_object()) {
                continue;
            }
            scsp::GroundTarget g;
            g.name = gt.value_string("name", "GT");
            g.lat_deg = gt.value_number("lat_deg", 0.0);
            g.lon_deg = gt.value_number("lon_deg", 0.0);
            g.alt_m = gt.value_number("alt_m", 0.0);
            s.ground_targets.push_back(g);
        }
    }

    appendConstellations(s, root);

    if (root.contains("satellites") && root["satellites"].is_array()) {
        for (const auto& ss : root["satellites"].as_array()) {
            if (!ss.is_object()) {
                continue;
            }
            scsp::sim::Satellite sat;
            sat.name = ss.value_string("name", "SAT");
            const auto kind = ss.value_string("kind", "eci");
            if (kind == "tle") {
                sat.use_sgp4 = true;
                sat.tle.name = sat.name;
                sat.tle.line1 = ss.value_string("line1", "");
                sat.tle.line2 = ss.value_string("line2", "");
            } else {
                const auto& r = ss["r_m"];
                const auto& v = ss["v_mps"];
                sat.initial.r_m.x = arrNum(r, 0);
                sat.initial.r_m.y = arrNum(r, 1);
                sat.initial.r_m.z = arrNum(r, 2);
                sat.initial.v_mps.x = arrNum(v, 0);
                sat.initial.v_mps.y = arrNum(v, 1);
                sat.initial.v_mps.z = arrNum(v, 2);
            }
            s.satellites.push_back(sat);
        }
    }

    if (root.contains("maneuvers") && root["maneuvers"].is_array()) {
        for (const auto& mm : root["maneuvers"].as_array()) {
            if (!mm.is_object()) {
                continue;
            }
            scsp::ManeuverEvent m;
            m.sat_name = mm.value_string("sat_name", "");
            m.time_sec = mm.value_number("time_sec", 0.0);
            m.type = mm.value_string("type", "impulsive");
            if (mm.contains("dv_mps")) {
                m.dv_mps[0] = arrNum(mm["dv_mps"], 0);
                m.dv_mps[1] = arrNum(mm["dv_mps"], 1);
                m.dv_mps[2] = arrNum(mm["dv_mps"], 2);
            }
            m.duration_sec = mm.value_number("duration_sec", 0.0);
            s.maneuvers.push_back(m);
        }
    }

    return s;
}

Value statusToJson(const JobStatusInfo& st) {
    Value out(Object{});
    out["id"] = st.id;
    out["state"] = toStateString(st.state);
    if (!st.error.empty()) {
        out["error"] = st.error;
    }
    return out;
}

Value artifactsToJson(const JobArtifacts& artifacts) {
    Value out(Object{});
    out["files"] = Array{};
    for (const auto& f : artifacts.files) {
        out["files"].as_array().push_back(Value(f));
    }

    out["ephemeris"] = Value(Object{});
    for (const auto& [sat, samples] : artifacts.ephemeris) {
        Value arr(Array{});
        for (const auto& s : samples) {
            Value item(Object{});
            item["t_sec"] = s.t_sec;
            item["position_m"] = Value(Object{});
            item["position_m"]["x"] = s.position_m.x;
            item["position_m"]["y"] = s.position_m.y;
            item["position_m"]["z"] = s.position_m.z;
            item["velocity_mps"] = Value(Object{});
            item["velocity_mps"]["x"] = s.velocity_mps.x;
            item["velocity_mps"]["y"] = s.velocity_mps.y;
            item["velocity_mps"]["z"] = s.velocity_mps.z;
            arr.as_array().push_back(std::move(item));
        }
        out["ephemeris"][sat] = std::move(arr);
    }

    return out;
}

struct HttpRequest {
    std::string method;
    std::string path;
    std::string body;
};

std::string trim(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) {
        ++a;
    }
    size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) {
        --b;
    }
    return s.substr(a, b - a);
}

HttpRequest parseHttpRequest(const std::string& raw) {
    const auto headerEnd = raw.find("\r\n\r\n");
    if (headerEnd == std::string::npos) {
        throw std::runtime_error("Malformed HTTP request.");
    }
    const auto headerPart = raw.substr(0, headerEnd);
    const auto body = raw.substr(headerEnd + 4);

    const auto firstLineEnd = headerPart.find("\r\n");
    const auto reqLine = firstLineEnd == std::string::npos ? headerPart : headerPart.substr(0, firstLineEnd);
    const auto sp1 = reqLine.find(' ');
    const auto sp2 = sp1 == std::string::npos ? std::string::npos : reqLine.find(' ', sp1 + 1);
    if (sp1 == std::string::npos || sp2 == std::string::npos) {
        throw std::runtime_error("Bad request line.");
    }

    HttpRequest req;
    req.method = reqLine.substr(0, sp1);
    req.path = reqLine.substr(sp1 + 1, sp2 - sp1 - 1);
    req.body = body;
    return req;
}

std::string httpResponse(int statusCode, const std::string& reason, const std::string& body) {
    std::string out;
    out += "HTTP/1.1 " + std::to_string(statusCode) + " " + reason + "\r\n";
    out += "Content-Type: application/json\r\n";
    out += "Content-Length: " + std::to_string(body.size()) + "\r\n";
    out += "Connection: close\r\n\r\n";
    out += body;
    return out;
}

std::string parseJobIdFromPath(const std::string& path, bool artifacts) {
    const std::string prefix = "/jobs/";
    if (path.rfind(prefix, 0) != 0) {
        return "";
    }
    std::string rest = path.substr(prefix.size());
    if (artifacts) {
        const std::string suffix = "/artifacts";
        if (rest.size() <= suffix.size() || rest.substr(rest.size() - suffix.size()) != suffix) {
            return "";
        }
        rest.resize(rest.size() - suffix.size());
    } else if (rest.find('/') != std::string::npos) {
        return "";
    }
    return rest;
}

std::string handleRequest(const HttpRequest& req, JobManager& jobs) {
    try {
        if (req.method == "POST" && req.path == "/jobs") {
            const auto payload = Value::parse(req.body);
            const auto scenario = scenarioFromJson(payload);
            const auto id = jobs.submit(scenario);
            const auto st = jobs.status(id);
            return httpResponse(200, "OK", statusToJson(st).dump(0));
        }

        if (req.method == "GET") {
            const auto idForStatus = parseJobIdFromPath(req.path, false);
            if (!idForStatus.empty()) {
                const auto st = jobs.status(idForStatus);
                return httpResponse(200, "OK", statusToJson(st).dump(0));
            }
            const auto idForArtifacts = parseJobIdFromPath(req.path, true);
            if (!idForArtifacts.empty()) {
                const auto a = jobs.artifacts(idForArtifacts);
                return httpResponse(200, "OK", artifactsToJson(a).dump(0));
            }
        }
    } catch (const std::exception& e) {
        Value err(Object{});
        err["error"] = e.what();
        return httpResponse(400, "Bad Request", err.dump(0));
    }

    Value err(Object{});
    err["error"] = "Not found";
    return httpResponse(404, "Not Found", err.dump(0));
}

int parsePortFromEnv() {
    const char* p = std::getenv("SCSP_JOB_SERVICE_PORT");
    if (p == nullptr || *p == '\0') {
        return 18080;
    }
    return std::clamp(std::atoi(p), 1, 65535);
}

} // namespace detail

} // namespace scsp::app

int main() {
#if !defined(_WIN32)
    std::cerr << "scsp_job_service is currently implemented for Windows only.\n";
    return 1;
#else
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "WSAStartup failed\n";
        return 1;
    }

    const int port = scsp::app::detail::parsePortFromEnv();
    SOCKET server = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (server == INVALID_SOCKET) {
        std::cerr << "socket failed\n";
        WSACleanup();
        return 1;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<u_short>(port));
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (bind(server, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        std::cerr << "bind failed\n";
        closesocket(server);
        WSACleanup();
        return 1;
    }
    if (listen(server, SOMAXCONN) == SOCKET_ERROR) {
        std::cerr << "listen failed\n";
        closesocket(server);
        WSACleanup();
        return 1;
    }

    std::cout << "scsp_job_service listening on 127.0.0.1:" << port << "\n";
    scsp::app::detail::JobManager jobs;
    for (;;) {
        SOCKET client = accept(server, nullptr, nullptr);
        if (client == INVALID_SOCKET) {
            continue;
        }

        std::string raw;
        char buf[4096];
        int headerEnd = -1;
        int contentLength = 0;
        for (;;) {
            const int n = recv(client, buf, sizeof(buf), 0);
            if (n <= 0) {
                break;
            }
            raw.append(buf, buf + n);
            if (headerEnd < 0) {
                const auto pos = raw.find("\r\n\r\n");
                if (pos != std::string::npos) {
                    headerEnd = static_cast<int>(pos + 4);
                    const auto headers = raw.substr(0, static_cast<size_t>(headerEnd));
                    const std::string clKey = "Content-Length:";
                    const auto clPos = headers.find(clKey);
                    if (clPos != std::string::npos) {
                        const auto lineEnd = headers.find("\r\n", clPos);
                        const auto line = headers.substr(clPos + clKey.size(), lineEnd - (clPos + clKey.size()));
                        contentLength = std::atoi(scsp::app::detail::trim(line).c_str());
                    }
                }
            }
            if (headerEnd >= 0) {
                const int bodyHave = static_cast<int>(raw.size()) - headerEnd;
                if (bodyHave >= contentLength) {
                    break;
                }
            }
        }

        std::string response;
        try {
            const auto req = scsp::app::detail::parseHttpRequest(raw);
            response = scsp::app::detail::handleRequest(req, jobs);
        } catch (const std::exception& e) {
            scsp::json::Value err(scsp::json::Object{});
            err["error"] = e.what();
            response = scsp::app::detail::httpResponse(400, "Bad Request", err.dump(0));
        }

        send(client, response.data(), static_cast<int>(response.size()), 0);
        closesocket(client);
    }

    closesocket(server);
    WSACleanup();
    return 0;
#endif
}
