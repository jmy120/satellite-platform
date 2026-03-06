#include "gui_backend.h"

#include "app/job_api.h"
#include "app/scenario_loader.h"

#include <cstdlib>
#include <stdexcept>

namespace scsp::app {

namespace {

BackendJobState toBackendJobState(JobState s) {
    switch (s) {
    case JobState::Queued:
        return BackendJobState::Queued;
    case JobState::Running:
        return BackendJobState::Running;
    case JobState::Succeeded:
        return BackendJobState::Succeeded;
    case JobState::Failed:
        return BackendJobState::Failed;
    }
    return BackendJobState::Failed;
}

class CoreGuiBackend final : public IGuiBackend {
public:
    explicit CoreGuiBackend(std::unique_ptr<IJobApi> jobApi)
        : jobApi_(std::move(jobApi)) {
        if (!jobApi_) {
            throw std::runtime_error("CoreGuiBackend requires a valid job API.");
        }
    }

    GuiScenarioSummary loadScenario(const std::string& path) override {
        loadedScenario_ = load_scenario_json(path);
        hasScenario_ = true;

        GuiScenarioSummary summary;
        summary.duration_sec = loadedScenario_.duration_sec;
        summary.step_sec = loadedScenario_.step_sec;
        summary.satellites.reserve(loadedScenario_.satellites.size());
        summary.ground_targets.reserve(loadedScenario_.ground_targets.size());

        for (const auto& sat : loadedScenario_.satellites) {
            summary.satellites.push_back({sat.name});
        }

        for (const auto& target : loadedScenario_.ground_targets) {
            summary.ground_targets.push_back({target.name, target.lat_deg, target.lon_deg});
        }

        return summary;
    }

    void saveLoadedScenario(const std::string& path) override {
        ensureScenarioLoaded();
        save_scenario_json(loadedScenario_, path);
    }

    std::string submitLoadedScenario() override {
        ensureScenarioLoaded();
        return jobApi_->submit(loadedScenario_);
    }

    BackendJobStatus queryJob(const std::string& jobId) const override {
        const auto status = jobApi_->status(jobId);
        return BackendJobStatus{status.id, toBackendJobState(status.state), status.error};
    }

    GuiEphemeris fetchJobEphemeris(const std::string& jobId) const override {
        return jobApi_->artifacts(jobId).ephemeris;
    }

    GuiEphemeris runLoadedScenario() override {
        const auto jobId = submitLoadedScenario();
        const auto jobStatus = queryJob(jobId);
        if (jobStatus.state == BackendJobState::Failed) {
            throw std::runtime_error(jobStatus.error.empty() ? "Simulation failed." : jobStatus.error);
        }
        if (jobStatus.state != BackendJobState::Succeeded) {
            throw std::runtime_error("Job did not reach completed state.");
        }
        return fetchJobEphemeris(jobId);
    }

private:
    void ensureScenarioLoaded() const {
        if (!hasScenario_) {
            throw std::runtime_error("No scenario loaded.");
        }
    }

    bool hasScenario_ = false;
    Scenario loadedScenario_;
    std::unique_ptr<IJobApi> jobApi_;
};

} // namespace

std::unique_ptr<IGuiBackend> createGuiBackend() {
    const char* mode = std::getenv("SCSP_GUI_BACKEND_MODE");
    if (mode != nullptr) {
        const std::string m(mode);
        if (m == "http") {
            return std::make_unique<CoreGuiBackend>(createHttpJobApi());
        }
        if (m == "mock") {
            return std::make_unique<CoreGuiBackend>(createMockJobApi());
        }
    }
    return std::make_unique<CoreGuiBackend>(createInProcessJobApi());
}

} // namespace scsp::app
