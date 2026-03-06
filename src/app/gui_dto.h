#pragma once

#include <string>
#include <unordered_map>
#include <vector>

namespace scsp::app {

struct GuiSatelliteSummary {
    std::string name;
};

struct GuiGroundTargetSummary {
    std::string name;
    double lat_deg = 0.0;
    double lon_deg = 0.0;
};

struct GuiScenarioSummary {
    double duration_sec = 0.0;
    double step_sec = 0.0;
    std::vector<GuiSatelliteSummary> satellites;
    std::vector<GuiGroundTargetSummary> ground_targets;
};

struct GuiVec3 {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

struct GuiEphemerisSample {
    double t_sec = 0.0;
    GuiVec3 position_m;
    GuiVec3 velocity_mps;
};

using GuiEphemeris = std::unordered_map<std::string, std::vector<GuiEphemerisSample>>;

} // namespace scsp::app
