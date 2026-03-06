#pragma once
#include "core/types.h"
#include <unordered_map>
#include <vector>
#include <string>

namespace scsp::analysis {

struct GridConfig {
  int n_lat = 50;
  int n_lon = 50;
  double lat_min = -60;
  double lat_max = 60;
  double lon_min = -180;
  double lon_max = 180;
};

struct GridPoint {
  double lat_deg;
  double lon_deg;
};

std::vector<GridPoint> make_grid(const GridConfig& g);

struct CoverageResult {
  // fraction covered at least once during the run
  double covered_fraction = 0;
  // average number of visible sats over all grid points and times (sampled)
  double avg_visible_sats = 0;
};

CoverageResult compute_grid_coverage(
  const std::unordered_map<std::string, std::vector<scsp::EphemerisSample>>& eph,
  std::int64_t epoch_unix,
  const GridConfig& grid,
  double min_elev_deg,
  int time_stride = 10 // sample every N epochs to control cost
);

} // namespace scsp::analysis
