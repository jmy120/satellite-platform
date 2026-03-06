#include "json/minijson.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>

#if defined(_WIN32)
#include <windows.h>
#include <winhttp.h>
#pragma comment(lib, "winhttp.lib")
#endif

namespace {

using scsp::json::Value;

struct HttpResponse {
    int status = 0;
    std::string body;
};

#if defined(_WIN32)
std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) {
        return std::wstring();
    }
    const int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (len <= 0) {
        throw std::runtime_error("MultiByteToWideChar failed.");
    }
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, out.data(), len);
    out.resize(static_cast<size_t>(len - 1));
    return out;
}

class WinHttpHandle {
public:
    explicit WinHttpHandle(HINTERNET h) : h_(h) {}
    ~WinHttpHandle() {
        if (h_ != nullptr) {
            WinHttpCloseHandle(h_);
        }
    }
    WinHttpHandle(const WinHttpHandle&) = delete;
    WinHttpHandle& operator=(const WinHttpHandle&) = delete;
    WinHttpHandle(WinHttpHandle&& other) noexcept : h_(other.h_) { other.h_ = nullptr; }
    WinHttpHandle& operator=(WinHttpHandle&& other) noexcept {
        if (this != &other) {
            if (h_ != nullptr) {
                WinHttpCloseHandle(h_);
            }
            h_ = other.h_;
            other.h_ = nullptr;
        }
        return *this;
    }
    HINTERNET get() const { return h_; }
    explicit operator bool() const { return h_ != nullptr; }

private:
    HINTERNET h_ = nullptr;
};

HttpResponse request(const std::string& method, const std::string& path, const std::string& body) {
    WinHttpHandle session(WinHttpOpen(L"SCSP-ContractTest/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                      WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!session) {
        throw std::runtime_error("WinHttpOpen failed.");
    }

    WinHttpHandle connect(WinHttpConnect(session.get(), L"127.0.0.1", 18080, 0));
    if (!connect) {
        throw std::runtime_error("WinHttpConnect failed.");
    }

    const auto methodW = utf8ToWide(method);
    const auto pathW = utf8ToWide(path);
    WinHttpHandle req(WinHttpOpenRequest(connect.get(), methodW.c_str(), pathW.c_str(), nullptr, WINHTTP_NO_REFERER,
                                         WINHTTP_DEFAULT_ACCEPT_TYPES, 0));
    if (!req) {
        throw std::runtime_error("WinHttpOpenRequest failed.");
    }

    const wchar_t* headers = L"Content-Type: application/json\r\n";
    LPVOID payload = body.empty() ? WINHTTP_NO_REQUEST_DATA : const_cast<char*>(body.data());
    DWORD payloadSize = body.empty() ? 0U : static_cast<DWORD>(body.size());

    if (!WinHttpSendRequest(req.get(), headers, static_cast<DWORD>(-1L), payload, payloadSize, payloadSize, 0)) {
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

void assertTrue(bool cond, const std::string& msg) {
    if (!cond) {
        throw std::runtime_error(msg);
    }
}

std::string stateStr(const Value& v) {
    const auto s = v.value_string("state", "");
    assertTrue(!s.empty(), "Response missing required field: state");
    assertTrue(s == "queued" || s == "running" || s == "succeeded" || s == "failed",
               "Invalid state enum: " + s);
    return s;
}

PROCESS_INFORMATION startService(const std::string& serviceExePath) {
    STARTUPINFOA si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};

    std::string cmd = "\"" + serviceExePath + "\"";
    if (!CreateProcessA(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        throw std::runtime_error("Failed to start scsp_job_service: " + serviceExePath);
    }
    return pi;
}

bool waitServiceReady() {
    for (int i = 0; i < 80; ++i) {
        try {
            const auto r = request("GET", "/jobs/not-exists", "");
            if (r.status == 400 || r.status == 404) {
                return true;
            }
        } catch (...) {
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    return false;
}

void stopService(PROCESS_INFORMATION& pi) {
    if (pi.hProcess != nullptr) {
        TerminateProcess(pi.hProcess, 0);
        WaitForSingleObject(pi.hProcess, 3000);
        CloseHandle(pi.hProcess);
        pi.hProcess = nullptr;
    }
    if (pi.hThread != nullptr) {
        CloseHandle(pi.hThread);
        pi.hThread = nullptr;
    }
}

void runContractChecks() {
    const std::string scenario = R"({
  "epoch_utc": "2026-01-01T00:00:00Z",
  "duration_sec": 300,
  "step_sec": 60,
  "satellites": [
    {
      "name": "SAT-1",
      "kind": "eci",
      "r_m": [7000000.0, 0.0, 0.0],
      "v_mps": [0.0, 7500.0, 0.0]
    }
  ],
  "ground_targets": [],
  "maneuvers": []
})";

    // 1) POST /jobs
    const auto submitRes = request("POST", "/jobs", scenario);
    assertTrue(submitRes.status == 200, "POST /jobs must return 200");
    const auto submitJson = Value::parse(submitRes.body);
    const auto jobId = submitJson.value_string("id", "");
    assertTrue(!jobId.empty(), "POST /jobs response missing id");
    std::string currentState = stateStr(submitJson);

    // 2) GET /jobs/{id} polling until terminal
    for (int i = 0; i < 120; ++i) {
        const auto stRes = request("GET", "/jobs/" + jobId, "");
        assertTrue(stRes.status == 200, "GET /jobs/{id} must return 200 for existing job");
        const auto stJson = Value::parse(stRes.body);
        currentState = stateStr(stJson);
        if (currentState == "succeeded" || currentState == "failed") {
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    assertTrue(currentState == "succeeded", "Job terminal state must be succeeded for valid scenario");

    // 3) GET /jobs/{id}/artifacts
    const auto artRes = request("GET", "/jobs/" + jobId + "/artifacts", "");
    assertTrue(artRes.status == 200, "GET /jobs/{id}/artifacts must return 200 after success");
    const auto artJson = Value::parse(artRes.body);
    assertTrue(artJson.contains("files") && artJson["files"].is_array(), "artifacts.files must exist and be array");
    assertTrue(artJson.contains("ephemeris") && artJson["ephemeris"].is_object(),
               "artifacts.ephemeris must exist and be object");
    assertTrue(artJson["ephemeris"].contains("SAT-1"), "artifacts.ephemeris must contain SAT-1");
    assertTrue(artJson["ephemeris"]["SAT-1"].is_array(), "artifacts.ephemeris['SAT-1'] must be array");

    // 4) Unknown route must be 404
    const auto unknownRes = request("GET", "/unknown", "");
    assertTrue(unknownRes.status == 404, "GET /unknown must return 404");

    // 5) Unknown job status must be 400
    const auto missingRes = request("GET", "/jobs/does-not-exist", "");
    assertTrue(missingRes.status == 400, "GET /jobs/{id} for missing job must return 400");
}
#endif

} // namespace

int main(int argc, char** argv) {
#if !defined(_WIN32)
    (void)argc;
    (void)argv;
    std::cerr << "jobs_api_contract_test currently supports Windows only.\n";
    return 1;
#else
    try {
        std::string serviceExe = "scsp_job_service.exe";
        if (argc >= 2 && argv[1] != nullptr) {
            serviceExe = argv[1];
        }

        auto pi = startService(serviceExe);
        const bool ready = waitServiceReady();
        if (!ready) {
            stopService(pi);
            throw std::runtime_error("scsp_job_service did not become ready on 127.0.0.1:18080");
        }

        runContractChecks();
        stopService(pi);
        std::cout << "[PASS] Jobs API contract v1 checks passed.\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "[FAIL] " << e.what() << "\n";
        return 1;
    }
#endif
}
