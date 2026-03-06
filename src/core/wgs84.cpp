#include "wgs84.h"
#include "constants.h"
#include <cmath>

namespace scsp::wgs84 {

Vec3 lla_to_ecef(double lat_deg, double lon_deg, double alt_m){
  const double a = scsp::constants::WGS84_A;
  const double e2 = scsp::constants::WGS84_E2;

  const double lat = lat_deg * scsp::constants::DEG2RAD;
  const double lon = lon_deg * scsp::constants::DEG2RAD;

  const double s = std::sin(lat);
  const double c = std::cos(lat);
  const double N = a / std::sqrt(1.0 - e2*s*s);

  const double x = (N + alt_m) * c * std::cos(lon);
  const double y = (N + alt_m) * c * std::sin(lon);
  const double z = (N * (1.0 - e2) + alt_m) * s;

  return {x,y,z};
}

std::tuple<double,double,double> ecef_to_lla(const Vec3& r){
  const double a = scsp::constants::WGS84_A;
  const double e2 = scsp::constants::WGS84_E2;

  const double x = r.x, y = r.y, z = r.z;
  const double lon = std::atan2(y, x);

  const double p = std::sqrt(x*x + y*y);
  double lat = std::atan2(z, p*(1.0 - e2)); // initial guess

  for(int it=0; it<8; it++){
    const double s = std::sin(lat);
    const double N = a / std::sqrt(1.0 - e2*s*s);
    const double alt = p/std::cos(lat) - N;
    const double lat_new = std::atan2(z, p*(1.0 - e2*(N/(N+alt))));
    lat = lat_new;
  }

  const double s = std::sin(lat);
  const double N = a / std::sqrt(1.0 - e2*s*s);
  const double alt = p/std::cos(lat) - N;

  return {lat*scsp::constants::RAD2DEG, lon*scsp::constants::RAD2DEG, alt};
}

void ecef_to_enu_matrix(double lat_deg, double lon_deg, double R[9]){
  // ENU = R * ECEF
  const double lat = lat_deg * scsp::constants::DEG2RAD;
  const double lon = lon_deg * scsp::constants::DEG2RAD;

  const double sL = std::sin(lat), cL = std::cos(lat);
  const double sO = std::sin(lon), cO = std::cos(lon);

  // rows: East, North, Up
  R[0] = -sO;        R[1] =  cO;       R[2] = 0;
  R[3] = -sL*cO;     R[4] = -sL*sO;    R[5] = cL;
  R[6] =  cL*cO;     R[7] =  cL*sO;    R[8] = sL;
}

} // namespace scsp::wgs84
