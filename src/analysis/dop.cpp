#include "dop.h"
#include "visibility.h"
#include "core/mat.h"
#include "core/wgs84.h"
#include "core/frames.h"
#include <cmath>
#include <stdexcept>

namespace scsp::analysis {

static bool build_H(const std::vector<scsp::Vec3>& sat_ecef, const scsp::Vec3& site_ecef, double lat_deg, double lon_deg,
                    double min_elev_deg, scsp::Mat& H, int& n_used){
  // H: n x 4, rows [ux uy uz 1] where u is LOS unit vector from receiver to sat in ENU? 
  // For DOP, we can work in ECEF as well, but interpret PDOP in local.
  // Here we do in ECEF: u_ecef = (sat - site)/||...||; H row = [u_x u_y u_z 1]
  std::vector<std::array<double,4>> rows;
  rows.reserve(sat_ecef.size());

  for(const auto& s : sat_ecef){
    const double elev = elevation_deg(s, site_ecef, lat_deg, lon_deg);
    if(elev < min_elev_deg) continue;
    const scsp::Vec3 rho = s - site_ecef;
    const double r = rho.norm();
    if(r < 1.0) continue;
    const scsp::Vec3 u = rho / r;
    rows.push_back({u.x, u.y, u.z, 1.0});
  }

  n_used = (int)rows.size();
  if(n_used < 4) return false;

  H = scsp::Mat(n_used, 4);
  for(int i=0;i<n_used;i++){
    H(i,0)=rows[i][0];
    H(i,1)=rows[i][1];
    H(i,2)=rows[i][2];
    H(i,3)=rows[i][3];
  }
  return true;
}

static void dop_from_Q(const scsp::Mat& Q, double& pdop, double& hdop, double& vdop, double& tdop){
  // Q is 4x4 covariance proportional matrix in ECEF.
  // For "PDOP" often uses (x,y,z). For local HDOP/VDOP, we need rotate to ENU at site:
  // For MVP, we compute pdop as sqrt(Qxx+Qyy+Qzz) and hdop as sqrt(Qxx+Qyy), vdop sqrt(Qzz), tdop sqrt(Qtt).
  pdop = std::sqrt(Q(0,0) + Q(1,1) + Q(2,2));
  hdop = std::sqrt(Q(0,0) + Q(1,1));
  vdop = std::sqrt(Q(2,2));
  tdop = std::sqrt(Q(3,3));
}

std::vector<DopSample> compute_dop(
  const std::unordered_map<std::string, std::vector<scsp::EphemerisSample>>& eph,
  std::int64_t epoch_unix,
  const std::vector<scsp::GroundTarget>& sites,
  double min_elev_deg,
  int time_stride){

  std::vector<DopSample> out;
  if(eph.empty() || sites.empty()) return out;

  const auto& first = eph.begin()->second;
  if(first.empty()) return out;

  // precompute site ecef
  std::vector<scsp::Vec3> site_ecef;
  site_ecef.reserve(sites.size());
  for(const auto& s : sites) site_ecef.push_back(scsp::wgs84::lla_to_ecef(s.lat_deg, s.lon_deg, s.alt_m));

  for(size_t ti=0; ti<first.size(); ti += std::max(1, time_stride)){
    const double t_sec = first[ti].t_sec;
    const std::int64_t t_unix = epoch_unix + (std::int64_t)std::llround(t_sec);

    std::vector<scsp::Vec3> sats_ecef;
    sats_ecef.reserve(eph.size());
    for(const auto& kv : eph){
      if(ti >= kv.second.size()) continue;
      sats_ecef.push_back(scsp::frames::eci_to_ecef(kv.second[ti].eci.r_m, t_unix));
    }

    for(size_t si=0; si<sites.size(); si++){
      scsp::Mat H;
      int n_used=0;
      DopSample s{};
      s.t_sec = t_sec;
      s.site = sites[si].name;

      if(build_H(sats_ecef, site_ecef[si], sites[si].lat_deg, sites[si].lon_deg, min_elev_deg, H, n_used)){
        s.n_sats = n_used;
        // Q = inv(H^T H)
        const scsp::Mat Ht = scsp::transpose(H);
        const scsp::Mat HtH = scsp::mul(Ht, H);
        try {
          const scsp::Mat Q = scsp::inverse(HtH);
          dop_from_Q(Q, s.pdop, s.hdop, s.vdop, s.tdop);
        } catch(...) {
          s.pdop = s.hdop = s.vdop = s.tdop = 0.0;
        }
      } else {
        s.n_sats = n_used;
      }

      out.push_back(s);
    }
  }

  return out;
}

} // namespace scsp::analysis
