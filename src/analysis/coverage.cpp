#include "coverage.h"
#include "visibility.h"
#include "core/wgs84.h"
#include "core/frames.h"
#include <cmath>

namespace scsp::analysis {

std::vector<GridPoint> make_grid(const GridConfig& g){
  std::vector<GridPoint> pts;
  pts.reserve(g.n_lat * g.n_lon);
  for(int i=0;i<g.n_lat;i++){
    double lat = g.lat_min + (g.lat_max - g.lat_min) * (double)i / (double)(g.n_lat - 1);
    for(int j=0;j<g.n_lon;j++){
      double lon = g.lon_min + (g.lon_max - g.lon_min) * (double)j / (double)(g.n_lon - 1);
      pts.push_back({lat, lon});
    }
  }
  return pts;
}

CoverageResult compute_grid_coverage(
  const std::unordered_map<std::string, std::vector<scsp::EphemerisSample>>& eph,
  std::int64_t epoch_unix,
  const GridConfig& grid,
  double min_elev_deg,
  int time_stride){

  CoverageResult r{};
  const auto pts = make_grid(grid);

  // build a time axis based on first sat
  if(eph.empty() || pts.empty()) return r;
  const auto& first = eph.begin()->second;
  if(first.empty()) return r;

  // precompute site ECEF and lat/lon for ENU
  std::vector<scsp::Vec3> site_ecef;
  site_ecef.reserve(pts.size());
  for(const auto& p : pts){
    site_ecef.push_back(scsp::wgs84::lla_to_ecef(p.lat_deg, p.lon_deg, 0.0));
  }

  std::vector<char> covered(pts.size(), 0);
  double sum_visible = 0.0;
  long long samples = 0;

  for(size_t ti=0; ti<first.size(); ti += std::max(1, time_stride)){
    const double t_sec = first[ti].t_sec;
    const std::int64_t t_unix = epoch_unix + (std::int64_t)std::llround(t_sec);

    // compute sat ECEF at this time for all sats
    std::vector<scsp::Vec3> sats_ecef;
    sats_ecef.reserve(eph.size());
    for(const auto& kv : eph){
      if(ti >= kv.second.size()) continue;
      sats_ecef.push_back(scsp::frames::eci_to_ecef(kv.second[ti].eci.r_m, t_unix));
    }

    for(size_t pi=0; pi<pts.size(); pi++){
      int visible_count = 0;
      for(const auto& sat_ecef : sats_ecef){
        const double elev = elevation_deg(sat_ecef, site_ecef[pi], pts[pi].lat_deg, pts[pi].lon_deg);
        if(elev >= min_elev_deg) visible_count++;
      }
      if(visible_count > 0) covered[pi] = 1;
      sum_visible += visible_count;
      samples++;
    }
  }

  int cov = 0;
  for(char c : covered) cov += (c!=0);
  r.covered_fraction = (double)cov / (double)covered.size();
  r.avg_visible_sats = (samples>0) ? (sum_visible/(double)samples) : 0.0;
  return r;
}

} // namespace scsp::analysis
