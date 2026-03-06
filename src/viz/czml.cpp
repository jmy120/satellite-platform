#include "czml.h"
#include "core/frames.h"
#include "core/time.h"
#include "io/csv.h"
#include "json/minijson.h"
#include <cmath>

namespace scsp::viz {

void write_czml(const std::string& path,
  const std::unordered_map<std::string, std::vector<scsp::EphemerisSample>>& eph,
  std::int64_t epoch_unix,
  int stride){

  using scsp::json::Value; using scsp::json::Array; using scsp::json::Object;
  Value czml(Array{});

  // document packet
  Value doc(Object{});
  doc["id"] = "document";
  doc["name"] = "scsp";
  doc["version"] = "1.0";
  doc["clock"] = Value(Object{});
  doc["clock"]["interval"] = scsp::time::unix_sec_to_utc(epoch_unix) + "/" + scsp::time::unix_sec_to_utc(epoch_unix + 1);
  doc["clock"]["currentTime"] = scsp::time::unix_sec_to_utc(epoch_unix);
  doc["clock"]["multiplier"] = 30;
  doc["clock"]["range"] = "LOOP_STOP";
  doc["clock"]["step"] = "SYSTEM_CLOCK_MULTIPLIER";
  czml.as_array().push_back(doc);

  // Determine end time from any sat
  std::int64_t end_unix = epoch_unix;
  if(!eph.empty() && !eph.begin()->second.empty()){
    end_unix = epoch_unix + (std::int64_t)std::llround(eph.begin()->second.back().t_sec);
    czml.as_array()[0]["clock"]["interval"] = scsp::time::unix_sec_to_utc(epoch_unix) + "/" + scsp::time::unix_sec_to_utc(end_unix);
  }

  for(const auto& kv : eph){
    const auto& name = kv.first;
    const auto& samples = kv.second;

    Value sat(Object{});
    sat["id"] = name;
    sat["name"] = name;
    sat["availability"] = scsp::time::unix_sec_to_utc(epoch_unix) + "/" + scsp::time::unix_sec_to_utc(end_unix);

    sat["label"] = Value(Object{});
    sat["label"]["text"] = name;
    sat["label"]["show"] = true;
    sat["label"]["scale"] = 0.5;

    // Position as cartesian in ECEF with epoch
    Value pos(Object{});
    pos["epoch"] = scsp::time::unix_sec_to_utc(epoch_unix);
    pos["cartesian"] = Array{};

    for(size_t i=0;i<samples.size(); i += std::max(1, stride)){
      const double t = samples[i].t_sec;
      const std::int64_t t_unix = epoch_unix + (std::int64_t)std::llround(t);
      const auto ecef = scsp::frames::eci_to_ecef(samples[i].eci.r_m, t_unix);

      pos["cartesian"].as_array().push_back(Value(t));
      pos["cartesian"].as_array().push_back(Value(ecef.x));
      pos["cartesian"].as_array().push_back(Value(ecef.y));
      pos["cartesian"].as_array().push_back(Value(ecef.z));
    }
    sat["position"] = pos;

    sat["point"] = Value(Object{});
    sat["point"]["pixelSize"] = 4;
    sat["point"]["show"] = true;
    czml.as_array().push_back(sat);
  }

  std::vector<std::string> lines;
  lines.push_back(czml.dump(2));
  scsp::io::write_lines(path, lines);
}

} // namespace scsp::viz
