#pragma once
#include "core/types.h"
#include <unordered_map>
#include <vector>
#include <string>

namespace scsp::viz {

// Write ground track GeoJSON (LineString) in WGS84 lon/lat degrees
void write_groundtrack_geojson(const std::string& path,
  const std::unordered_map<std::string, std::vector<scsp::EphemerisSample>>& eph,
  std::int64_t epoch_unix,
  int stride = 5);

} // namespace scsp::viz
