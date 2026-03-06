#pragma once

#include "app/gui_dto.h"
#include <memory>
#include <string>

namespace scsp::app {

enum class BackendJobState {
    Queued,
    Running,
    Succeeded,
    Failed
};

struct BackendJobStatus {
    std::string id;
    BackendJobState state = BackendJobState::Queued;
    std::string error;
};

class IGuiBackend {
public:
    virtual ~IGuiBackend() = default;

    virtual GuiScenarioSummary loadScenario(const std::string& path) = 0;
    virtual void saveLoadedScenario(const std::string& path) = 0;
    virtual std::string submitLoadedScenario() = 0;
    virtual BackendJobStatus queryJob(const std::string& jobId) const = 0;
    virtual GuiEphemeris fetchJobEphemeris(const std::string& jobId) const = 0;
    virtual GuiEphemeris runLoadedScenario() = 0;
};

std::unique_ptr<IGuiBackend> createGuiBackend();

} // namespace scsp::app
