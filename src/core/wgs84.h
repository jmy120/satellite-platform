#pragma once
#include "vec3.h"
#include <tuple>

namespace scsp::wgs84 {

// Geodetic lat/lon/alt -> ECEF (meters)
Vec3 lla_to_ecef(double lat_deg, double lon_deg, double alt_m);

// ECEF -> geodetic lat/lon/alt (deg,deg,m) using iterative method
std::tuple<double,double,double> ecef_to_lla(const Vec3& r_ecef);

// ENU rotation matrix components: ECEF -> ENU at site
// returns 3x3 in row-major
void ecef_to_enu_matrix(double lat_deg, double lon_deg, double R[9]);

} // namespace scsp::wgs84
