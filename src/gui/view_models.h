#pragma once

#include <string>
#include <unordered_map>
#include <vector>

namespace scsp::gui {

struct SatelliteSummary {
    std::string name;
};

struct GroundTargetSummary {
    std::string name;
    double lat_deg = 0.0;
    double lon_deg = 0.0;
};

struct ScenarioSummary {
    double duration_sec = 0.0;
    double step_sec = 0.0;
    std::vector<SatelliteSummary> satellites;
    std::vector<GroundTargetSummary> ground_targets;
};

struct Vec3 {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

struct EphemerisSample {
    double t_sec = 0.0;
    Vec3 position_m;
    Vec3 velocity_mps;
};

using Ephemeris = std::unordered_map<std::string, std::vector<EphemerisSample>>;

} // namespace scsp::gui
