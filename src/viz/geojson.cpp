#include "geojson.h"
#include "core/frames.h"
#include "core/wgs84.h"
#include "io/csv.h"
#include "json/minijson.h"
#include <cmath>

namespace scsp::viz {

void write_groundtrack_geojson(const std::string& path,
  const std::unordered_map<std::string, std::vector<scsp::EphemerisSample>>& eph,
  std::int64_t epoch_unix,
  int stride){

  using scsp::json::Value; using scsp::json::Array; using scsp::json::Object;
  Value fc(Object{});
  fc["type"] = "FeatureCollection";
  fc["features"] = Array{};

  for(const auto& kv : eph){
    const auto& name = kv.first;
    const auto& samples = kv.second;
    Value feat(Object{});
    feat["type"] = "Feature";
    feat["properties"] = Value(Object{{"name", Value(name)}});

    Value coords(Array{});
    for(size_t i=0;i<samples.size(); i += std::max(1, stride)){
      const std::int64_t t_unix = epoch_unix + (std::int64_t)std::llround(samples[i].t_sec);
      const auto ecef = scsp::frames::eci_to_ecef(samples[i].eci.r_m, t_unix);
      auto [lat, lon, alt] = scsp::wgs84::ecef_to_lla(ecef);
      (void)alt;
      coords.as_array().push_back(Value(Array{Value(lon), Value(lat)}));
    }
    Value geom(Object{});
    geom["type"] = "LineString";
    geom["coordinates"] = coords;
    feat["geometry"] = geom;
    fc["features"].as_array().push_back(feat);
  }

  std::vector<std::string> lines;
  lines.push_back(fc.dump(2));
  scsp::io::write_lines(path, lines);
}

} // namespace scsp::viz
