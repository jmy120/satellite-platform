#include "scenario_loader.h"
#include "core/constants.h"
#include "core/orbit.h"
#include "io/tle.h"
#include "core/time.h"
#include <fstream>
#include "json/minijson.h"
#include <stdexcept>

namespace scsp::app {

static scsp::json::Value read_json_file(const std::string& path){
  std::ifstream f(path);
  if(!f) throw std::runtime_error("Cannot open scenario: " + path);
  std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  scsp::json::Value j = scsp::json::Value::parse(content);
  
  return j;
}


Scenario load_scenario_json(const std::string& path){
  Scenario s;
  auto j = read_json_file(path);

  s.epoch_utc = j.value_string("epoch_utc", s.epoch_utc);
  s.duration_sec = j.value_number("duration_sec", s.duration_sec);
  s.step_sec = j.value_number("step_sec", s.step_sec);

  if(j.contains("analysis")){
    auto a = j["analysis"];
    s.min_elevation_deg = a.value_number("min_elevation_deg", s.min_elevation_deg);
    if(a.contains("grid")){
      auto g = a["grid"];
      s.grid.n_lat = g.value_int("n_lat", s.grid.n_lat);
      s.grid.n_lon = g.value_int("n_lon", s.grid.n_lon);
      s.grid.lat_min = g.value_number("lat_min", s.grid.lat_min);
      s.grid.lat_max = g.value_number("lat_max", s.grid.lat_max);
      s.grid.lon_min = g.value_number("lon_min", s.grid.lon_min);
      s.grid.lon_max = g.value_number("lon_max", s.grid.lon_max);
    }

  // payload defaults (skipped, not implemented in Scenario struct)
  // if(j.contains("payload_defaults")){
  //   auto p = j["payload_defaults"];
  //   s.payload_defaults.clock_bias_m = p.value_number("clock_bias_m", s.payload_defaults.clock_bias_m);
  //   s.payload_defaults.clock_drift_mps = p.value_number("clock_drift_mps", s.payload_defaults.clock_drift_mps);
  //   s.payload_defaults.code_phase_sigma_m = p.value_number("code_phase_sigma_m", s.payload_defaults.code_phase_sigma_m);
  //   s.payload_defaults.carrier_phase_sigma_m = p.value_number("carrier_phase_sigma_m", s.payload_defaults.carrier_phase_sigma_m);
  //   s.payload_defaults.iono_sigma_m = p.value_number("iono_sigma_m", s.payload_defaults.iono_sigma_m);
  //   s.payload_defaults.tropo_sigma_m = p.value_number("tropo_sigma_m", s.payload_defaults.tropo_sigma_m);
  // }
  }

  // ground targets
  if(j.contains("ground_targets")){
    for(const auto& gt : j["ground_targets"].as_array()){
      scsp::GroundTarget g;
      g.name = gt.value_string("name", "GT");
      g.lat_deg = gt.value_number("lat_deg", 0.0);
      g.lon_deg = gt.value_number("lon_deg", 0.0);
      g.alt_m = gt.value_number("alt_m", 0.0);
      s.ground_targets.push_back(g);
    }
  }

  // constellations
  if(j.contains("constellations")){
    for(const auto& cc : j["constellations"].as_array()){
      const std::string type = cc.value_string("type", "");
      if(type == "walker_delta"){
        scsp::WalkerDeltaConfig w;
        w.name = cc.value_string("name", "walker");
        w.planes = cc.value_int("planes", 1);
        w.sats_per_plane = cc.value_int("sats_per_plane", 1);
        w.phasing = cc.value_int("phasing", 0);
        w.altitude_m = cc.value_number("altitude_m", 550000.0);
        w.inclination_deg = cc.value_number("inclination_deg", 53.0);
        w.mean_anomaly0_deg = cc.value_number("mean_anomaly0_deg", 0.0);
        w.raan0_deg = cc.value_number("raan0_deg", 0.0);
        s.constellations.push_back(w);

        // expand into satellites immediately
        auto sats = scsp::orbit::generate_walker_delta(w, scsp::constants::MU_EARTH, scsp::constants::WGS84_A);
        for(auto& [name, st] : sats){
          scsp::sim::Satellite sat;
          sat.name = name;
          sat.initial = st;
          sat.use_sgp4 = false;
          s.satellites.push_back(sat);
        }
      }
    }
  }

  // satellites explicit (optional)
  if(j.contains("satellites")){
    for(const auto& ss : j["satellites"].as_array()){
      scsp::sim::Satellite sat;
      sat.name = ss.value_string("name", "SAT");
      const std::string kind = ss.value_string("kind", "kepler");
      // payload (skipped, not implemented in Satellite struct)
      // sat.payload = s.payload_defaults;
      // if(ss.contains("payload")){
      //   auto p = ss["payload"];
      //   sat.payload.clock_bias_m = p.value_number("clock_bias_m", sat.payload.clock_bias_m);
      //   sat.payload.clock_drift_mps = p.value_number("clock_drift_mps", sat.payload.clock_drift_mps);
      //   sat.payload.code_phase_sigma_m = p.value_number("code_phase_sigma_m", sat.payload.code_phase_sigma_m);
      //   sat.payload.carrier_phase_sigma_m = p.value_number("carrier_phase_sigma_m", sat.payload.carrier_phase_sigma_m);
      //   sat.payload.iono_sigma_m = p.value_number("iono_sigma_m", sat.payload.iono_sigma_m);
      //   sat.payload.tropo_sigma_m = p.value_number("tropo_sigma_m", sat.payload.tropo_sigma_m);
      // }

      if(kind == "kepler"){
        scsp::orbit::Keplerian k;
        k.a_m = ss.value_number("a_m", scsp::constants::WGS84_A + 550000.0);
        k.e = ss.value_number("e", 0.0);
        k.i_rad = ss.value_number("i_deg", 53.0) * scsp::constants::DEG2RAD;
        k.raan_rad = ss.value_number("raan_deg", 0.0) * scsp::constants::DEG2RAD;
        k.argp_rad = ss.value_number("argp_deg", 0.0) * scsp::constants::DEG2RAD;
        k.nu_rad = ss.value_number("nu_deg", 0.0) * scsp::constants::DEG2RAD;
        sat.initial = scsp::orbit::kepler_to_eci(k, scsp::constants::MU_EARTH);
      } else if(kind == "tle"){
        sat.use_sgp4 = true;
        sat.tle.name = sat.name;
        sat.tle.line1 = ss.value_string("line1", "");
        sat.tle.line2 = ss.value_string("line2", "");
      }
      s.satellites.push_back(sat);
    }
  }

  // maneuvers
  if(j.contains("maneuvers")){
    for(const auto& mm : j["maneuvers"].as_array()){
      scsp::ManeuverEvent m;
      m.sat_name = mm.value_string("sat_name", "");
      m.time_sec = mm.value_number("time_sec", 0.0);
      m.type = mm.value_string("type", "impulsive");
      if(mm.contains("dv_mps") && mm["dv_mps"].is_array() && mm["dv_mps"].size()==3){
        m.dv_mps[0] = mm["dv_mps"][0].as_number();
        m.dv_mps[1] = mm["dv_mps"][1].as_number();
        m.dv_mps[2] = mm["dv_mps"][2].as_number();
      }
      m.duration_sec = mm.value_number("duration_sec", 0.0);
      s.maneuvers.push_back(m);
    }
  }

  return s;
}

void save_scenario_json(const Scenario& s, const std::string& path){
  using scsp::json::Value; using scsp::json::Array; using scsp::json::Object;
  Value j(Object{});

  j["epoch_utc"] = s.epoch_utc;
  j["duration_sec"] = s.duration_sec;
  j["step_sec"] = s.step_sec;

  // payload defaults (skipped, not implemented in Scenario struct)
  // j["payload_defaults"] = Value(Object{});
  // j["payload_defaults"]["clock_bias_m"] = s.payload_defaults.clock_bias_m;
  // j["payload_defaults"]["clock_drift_mps"] = s.payload_defaults.clock_drift_mps;
  // j["payload_defaults"]["code_phase_sigma_m"] = s.payload_defaults.code_phase_sigma_m;
  // j["payload_defaults"]["carrier_phase_sigma_m"] = s.payload_defaults.carrier_phase_sigma_m;
  // j["payload_defaults"]["iono_sigma_m"] = s.payload_defaults.iono_sigma_m;
  // j["payload_defaults"]["tropo_sigma_m"] = s.payload_defaults.tropo_sigma_m;


  // constellations
  j["constellations"] = Array{};
  for(const auto& c : s.constellations){
    Object o;
    o["name"] = c.name;
    o["type"] = "walker_delta";
    o["planes"] = c.planes;
    o["sats_per_plane"] = c.sats_per_plane;
    o["phasing"] = c.phasing;
    o["altitude_m"] = c.altitude_m;
    o["inclination_deg"] = c.inclination_deg;
    o["mean_anomaly0_deg"] = c.mean_anomaly0_deg;
    o["raan0_deg"] = c.raan0_deg;
    j["constellations"].as_array().push_back(Value(std::move(o)));
  }

  // ground targets
  j["ground_targets"] = Array{};
  for(const auto& g : s.ground_targets){
    Object o;
    o["name"] = g.name;
    o["lat_deg"] = g.lat_deg;
    o["lon_deg"] = g.lon_deg;
    o["alt_m"] = g.alt_m;
    j["ground_targets"].as_array().push_back(Value(std::move(o)));
  }

  // analysis
  j["analysis"] = Value(Object{});
  j["analysis"]["min_elevation_deg"] = s.min_elevation_deg;
  j["analysis"]["grid"] = Value(Object{});
  j["analysis"]["grid"]["n_lat"] = s.grid.n_lat;
  j["analysis"]["grid"]["n_lon"] = s.grid.n_lon;
  j["analysis"]["grid"]["lat_min"] = s.grid.lat_min;
  j["analysis"]["grid"]["lat_max"] = s.grid.lat_max;
  j["analysis"]["grid"]["lon_min"] = s.grid.lon_min;
  j["analysis"]["grid"]["lon_max"] = s.grid.lon_max;

  // maneuvers
  j["maneuvers"] = Array{};
  for(const auto& m : s.maneuvers){
    Object o;
    o["sat_name"] = m.sat_name;
    o["time_sec"] = m.time_sec;
    o["type"] = m.type;
    o["dv_mps"] = Value(Array{ Value(m.dv_mps[0]), Value(m.dv_mps[1]), Value(m.dv_mps[2]) });
    o["duration_sec"] = m.duration_sec;
    j["maneuvers"].as_array().push_back(Value(std::move(o)));
  }

  std::ofstream f(path);
  if(!f) throw std::runtime_error("Cannot write: " + path);
  f << j.dump(2);
}


} // namespace scsp::app
