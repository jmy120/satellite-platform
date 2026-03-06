#include "visibility.h"
#include "core/constants.h"
#include "core/frames.h"
#include "core/wgs84.h"
#include <cmath>

namespace scsp::analysis {

bool line_of_sight_sphere(const scsp::Vec3& r1, const scsp::Vec3& r2, double R){
  // Check if segment intersects sphere centered at origin
  const scsp::Vec3 d = r2 - r1;
  const double dd = scsp::dot(d, d);
  if(dd < 1e-12) return true;

  double t = - scsp::dot(r1, d) / dd;
  if(t < 0) t = 0;
  if(t > 1) t = 1;
  const scsp::Vec3 c = r1 + d * t;
  return (c.norm() >= R);
}

double elevation_deg(const scsp::Vec3& sat_ecef, const scsp::Vec3& site_ecef, double lat_deg, double lon_deg){
  const scsp::Vec3 rho = sat_ecef - site_ecef;

  double R[9];
  scsp::wgs84::ecef_to_enu_matrix(lat_deg, lon_deg, R);

  const scsp::Vec3 enu{
    R[0]*rho.x + R[1]*rho.y + R[2]*rho.z,
    R[3]*rho.x + R[4]*rho.y + R[5]*rho.z,
    R[6]*rho.x + R[7]*rho.y + R[8]*rho.z
  };

  const double horiz = std::sqrt(enu.x*enu.x + enu.y*enu.y);
  const double elev = std::atan2(enu.z, horiz);
  return elev * scsp::constants::RAD2DEG;
}

VisibilityStats compute_inter_sat_visibility(
  const std::unordered_map<std::string, std::vector<scsp::EphemerisSample>>& eph,
  double earth_radius_m){

  VisibilityStats st;
  // naive O(N^2*T) (ok for demo; can optimize with partitioning)
  std::vector<std::string> names;
  names.reserve(eph.size());
  for(const auto& kv : eph) names.push_back(kv.first);

  for(size_t i=0;i<names.size();i++){
    for(size_t j=i+1;j<names.size();j++){
      const auto& a = names[i];
      const auto& b = names[j];
      const auto& ea = eph.at(a);
      const auto& eb = eph.at(b);
      const size_t n = std::min(ea.size(), eb.size());
      int vis = 0;
      for(size_t k=0;k<n;k++){
        if(line_of_sight_sphere(ea[k].eci.r_m, eb[k].eci.r_m, earth_radius_m)) vis++;
      }
      const double frac = (n>0) ? (double)vis/(double)n : 0.0;
      st.fraction_visible[a + "->" + b] = frac;
      st.fraction_visible[b + "->" + a] = frac;
    }
  }
  return st;
}

std::vector<GroundVisibilitySample> compute_ground_visibility(
  const std::unordered_map<std::string, std::vector<scsp::EphemerisSample>>& eph,
  std::int64_t epoch_unix,
  const std::vector<scsp::GroundTarget>& sites,
  double min_elev_deg){

  std::vector<GroundVisibilitySample> out;

  // precompute site ecef
  struct SiteCEF { scsp::GroundTarget gt; scsp::Vec3 ecef; };
  std::vector<SiteCEF> ss;
  ss.reserve(sites.size());
  for(const auto& s : sites){
    ss.push_back({s, scsp::wgs84::lla_to_ecef(s.lat_deg, s.lon_deg, s.alt_m)});
  }

  for(const auto& kv : eph){
    const auto& sat_name = kv.first;
    const auto& samples = kv.second;
    for(const auto& smp : samples){
      const std::int64_t t_unix = epoch_unix + (std::int64_t)std::llround(smp.t_sec);
      const scsp::Vec3 sat_ecef = scsp::frames::eci_to_ecef(smp.eci.r_m, t_unix);

      for(const auto& site : ss){
        const double elev = elevation_deg(sat_ecef, site.ecef, site.gt.lat_deg, site.gt.lon_deg);
        const bool vis = elev >= min_elev_deg;
        out.push_back({smp.t_sec, sat_name, site.gt.name, vis, elev});
      }
    }
  }

  return out;
}

} // namespace scsp::analysis
