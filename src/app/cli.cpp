#include "cli.h"
#include "scenario_loader.h"
#include "core/time.h"
#include "core/constants.h"
#include "io/fs.h"
#include "io/csv.h"
#include "analysis/visibility.h"
#include "analysis/coverage.h"
#include "analysis/dop.h"
#include "report/report.h"
#include "viz/geojson.h"
#include "viz/czml.h"
#include "sim/simulator.h"
#include "io/tle.h"

#include <iostream>
#include <unordered_map>
#include <sstream>
#include <stdexcept>
#include <algorithm>

namespace scsp::app {

static std::string get_arg(const std::vector<std::string>& args, const std::string& key, const std::string& def=""){
  for(size_t i=0;i+1<args.size();i++){
    if(args[i]==key) return args[i+1];
  }
  return def;
}
static int get_arg_int(const std::vector<std::string>& args, const std::string& key, int def){
  auto s = get_arg(args,key,"");
  if(s.empty()) return def;
  return std::stoi(s);
}
static double get_arg_double(const std::vector<std::string>& args, const std::string& key, double def){
  auto s = get_arg(args,key,"");
  if(s.empty()) return def;
  return std::stod(s);
}
static bool has(const std::vector<std::string>& args, const std::string& key){
  return std::find(args.begin(), args.end(), key) != args.end();
}

Cmd parse_cmd(int argc, char** argv){
  Cmd c;
  if(argc < 2){ c.name="help"; return c; }
  c.name = argv[1];
  for(int i=2;i<argc;i++) c.args.push_back(argv[i]);
  return c;
}

static scsp::DynamicsModelType parse_model(const std::string& s){
  if(s=="two_body") return scsp::DynamicsModelType::TwoBody;
  if(s=="j2") return scsp::DynamicsModelType::J2;
  if(s=="sgp4") return scsp::DynamicsModelType::SGP4;
  if(s=="cr3bp") return scsp::DynamicsModelType::CR3BP_EM;
  return scsp::DynamicsModelType::J2;
}

int cmd_gen_walker(const std::vector<std::string>& args){
  Scenario sc;
  sc.epoch_utc = get_arg(args, "--epoch", sc.epoch_utc);
  sc.duration_sec = get_arg_double(args, "--duration-sec", sc.duration_sec);
  sc.step_sec = get_arg_double(args, "--step-sec", sc.step_sec);

  WalkerDeltaConfig w;
  w.name = get_arg(args, "--name", "walker");
  w.planes = get_arg_int(args, "--planes", 24);
  w.sats_per_plane = get_arg_int(args, "--sats-per-plane", 12);
  w.phasing = get_arg_int(args, "--phasing", 1);
  w.altitude_m = get_arg_double(args, "--alt-km", 550.0) * 1000.0;
  w.inclination_deg = get_arg_double(args, "--inc-deg", 53.0);
  sc.constellations.push_back(w);

  // default one ground target
  sc.ground_targets.push_back({"HDU", 30.293, 120.150, 0.0});

  // also add a maneuver demo (optional)
  if(has(args, "--add-demo-maneuver")){
    sc.maneuvers.push_back({"walker-P0-S0", 3600.0, "impulsive", {0.0, 5.0, 0.0}, 0.0});
  }

  const std::string out = get_arg(args, "--out", "scenario.json");
  save_scenario_json(sc, out);
  std::cout << "Wrote scenario: " << out << "\n";
  return 0;
}

int cmd_import_tle(const std::vector<std::string>& args){
  const std::string tle_file = get_arg(args, "--tle-file", "");
  if(tle_file.empty()){
    std::cerr << "missing --tle-file\n";
    return 2;
  }
  Scenario sc;
  sc.epoch_utc = get_arg(args, "--epoch", sc.epoch_utc);
  sc.duration_sec = get_arg_double(args, "--duration-sec", sc.duration_sec);
  sc.step_sec = get_arg_double(args, "--step-sec", sc.step_sec);

  auto tles = scsp::io::read_tle_file(tle_file);
  for(const auto& t : tles){
    scsp::sim::Satellite sat;
    sat.name = t.name.empty()? "SAT" : t.name;
    sat.use_sgp4 = true;
    sat.tle = t;
    sc.satellites.push_back(sat);
  }

  // default ground target
  sc.ground_targets.push_back({"HDU", 30.293, 120.150, 0.0});

  const std::string out = get_arg(args, "--out", "scenario_tle.json");
  save_scenario_json(sc, out);
  std::cout << "Wrote scenario: " << out << "\n";
  return 0;
}

int cmd_run(const std::vector<std::string>& args){
  const std::string scenario_path = get_arg(args, "--scenario", "");
  if(scenario_path.empty()){
    std::cerr << "missing --scenario scenario.json\n";
    return 2;
  }
  Scenario sc = load_scenario_json(scenario_path);

  const std::string out = get_arg(args, "--out", "out_run");
  scsp::io::ensure_dir(out);
  scsp::io::ensure_dir(scsp::io::join(out,"ephemeris"));
  scsp::io::ensure_dir(scsp::io::join(out,"analysis"));
  scsp::io::ensure_dir(scsp::io::join(out,"report"));
  scsp::io::ensure_dir(scsp::io::join(out,"viz"));

  const std::string model_s = get_arg(args, "--model", "j2");
  const auto model = parse_model(model_s);

  const double dt = get_arg_double(args, "--dt", sc.step_sec);
  const double days = get_arg_double(args, "--days", sc.duration_sec/86400.0);

  scsp::sim::SimConfig cfg;
  cfg.epoch_unix = scsp::time::parse_utc_to_unix_sec(sc.epoch_utc);
  cfg.step_sec = dt;
  cfg.duration_sec = days * 86400.0;
  cfg.threads = get_arg_int(args, "--threads", 4);
  cfg.model = model;

  // integrator options
  cfg.integ.adaptive = !has(args, "--fixed-step");
  cfg.integ.rtol = get_arg_double(args, "--rtol", 1e-9);
  cfg.integ.atol = get_arg_double(args, "--atol", 1e-9);
  cfg.integ.dt_min = get_arg_double(args, "--dt-min", 0.01);
  cfg.integ.dt_max = get_arg_double(args, "--dt-max", 600.0);

  // maneuvers by sat
  std::unordered_map<std::string, std::vector<scsp::ManeuverEvent>> man_by_sat;
  for(const auto& m : sc.maneuvers){
    man_by_sat[m.sat_name].push_back(m);
  }
  for(auto& kv : man_by_sat){
    kv.second = scsp::sim::sort_maneuvers(kv.second);
  }

  // satellites: if scenario has constellations, satellites already expanded;
  // if scenario has explicit satellites, they are in sc.satellites.
  if(sc.satellites.empty() && !sc.constellations.empty()){
    // already expanded in loader when reading constellations
  }

  std::cout << "Running sim: sats=" << sc.satellites.size()
            << ", days=" << days << ", dt=" << dt
            << ", model=" << model_s
            << ", threads=" << cfg.threads << "\n";

  auto simres = scsp::sim::run_simulation(cfg, sc.satellites, man_by_sat);

  // write per-sat csv
  for(const auto& kv : simres.eph){
    const auto& name = kv.first;
    const auto& samples = kv.second;
    std::vector<std::string> lines;
    lines.reserve(samples.size()+1);
    lines.push_back("t_sec,rx_m,ry_m,rz_m,vx_mps,vy_mps,vz_mps");
    for(const auto& smp : samples){
      std::ostringstream oss;
      oss << smp.t_sec << ","
          << smp.eci.r_m.x << "," << smp.eci.r_m.y << "," << smp.eci.r_m.z << ","
          << smp.eci.v_mps.x << "," << smp.eci.v_mps.y << "," << smp.eci.v_mps.z;
      lines.push_back(oss.str());
    }
    scsp::io::write_lines(scsp::io::join(out, "ephemeris/" + name + ".csv"), lines);
  }

  // Analysis: inter-sat visibility (warning: O(N^2*T))
  scsp::analysis::VisibilityStats inter = scsp::analysis::compute_inter_sat_visibility(simres.eph, scsp::constants::WGS84_A);

  // Analysis: grid coverage
  scsp::analysis::CoverageResult cov = scsp::analysis::compute_grid_coverage(
    simres.eph, cfg.epoch_unix, sc.grid, sc.min_elevation_deg, /*time_stride=*/10);

  // Analysis: DOP
  auto dop = scsp::analysis::compute_dop(simres.eph, cfg.epoch_unix, sc.ground_targets, sc.min_elevation_deg, /*time_stride=*/1);

  // report
  auto summary = scsp::report::make_summary(sc.epoch_utc, cfg.duration_sec, cfg.step_sec, cov, inter, dop);
  scsp::report::write_report_bundle(scsp::io::join(out,"report"), summary, cov, dop, inter);

  // viz exports
  scsp::viz::write_groundtrack_geojson(scsp::io::join(out,"viz/tracks.geojson"), simres.eph, cfg.epoch_unix, 5);
  scsp::viz::write_czml(scsp::io::join(out,"viz/tracks.czml"), simres.eph, cfg.epoch_unix, 5);

  std::cout << "Done. Open: " << scsp::io::join(out,"report/report.html") << "\n";
  return 0;
}

void print_help(){
  std::cout <<
R"(SCSP CLI

Commands:
  gen-walker   Generate a Walker-Delta constellation scenario JSON
  import-tle   Import TLE file and generate scenario JSON
  run          Run simulation + analysis + report

Examples:
  scsp gen-walker --planes 24 --sats-per-plane 12 --alt-km 550 --inc-deg 53 --out scenario.json
  scsp import-tle --tle-file tle.txt --out scenario_tle.json
  scsp run --scenario scenario.json --out out_run --model j2 --dt 60 --days 7 --threads 8

run options:
  --model two_body|j2|sgp4|cr3bp
  --dt <sec>          sample step
  --days <days>       duration
  --threads <n>
  --fixed-step        disable adaptive integrator (use RK4)
  --rtol/--atol       adaptive tolerances
)";
}

} // namespace scsp::app
