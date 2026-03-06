#pragma once
#include "core/types.h"
#include <unordered_map>
#include <vector>
#include <string>

namespace scsp::analysis {

struct DopSample {
  double t_sec = 0;
  std::string site;
  int n_sats = 0;
  double pdop = 0;
  double hdop = 0;
  double vdop = 0;
  double tdop = 0;
};

std::vector<DopSample> compute_dop(
  const std::unordered_map<std::string, std::vector<scsp::EphemerisSample>>& eph,
  std::int64_t epoch_unix,
  const std::vector<scsp::GroundTarget>& sites,
  double min_elev_deg,
  int time_stride = 1
);

} // namespace scsp::analysis
