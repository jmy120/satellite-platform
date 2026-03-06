#pragma once

#include "app/gui_dto.h"
#include "app/scenario_loader.h"
#include <memory>
#include <string>
#include <vector>

namespace scsp::app {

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

class IJobApi {
public:
    virtual ~IJobApi() = default;
    virtual std::string submit(const Scenario& scenario) = 0;
    virtual JobStatusInfo status(const std::string& jobId) const = 0;
    virtual JobArtifacts artifacts(const std::string& jobId) const = 0;
};

std::unique_ptr<IJobApi> createInProcessJobApi();
std::unique_ptr<IJobApi> createHttpJobApi();
std::unique_ptr<IJobApi> createMockJobApi();

} // namespace scsp::app
