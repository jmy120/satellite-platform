#pragma once
#include "types.h"
#include <tuple>
#include <string>

namespace scsp::orbit {

struct Keplerian {
  double a_m = 0;      // semi-major axis [m]
  double e = 0;        // eccentricity
  double i_rad = 0;    // inclination [rad]
  double raan_rad = 0; // RAAN [rad]
  double argp_rad = 0; // argument of perigee [rad]
  double nu_rad = 0;   // true anomaly [rad]
};

StateECI kepler_to_eci(const Keplerian& kep, double mu);

Keplerian eci_to_kepler(const StateECI& s, double mu);

// Generate Walker-Delta constellation satellites (circular) into (name, state)
std::vector<std::pair<std::string, StateECI>>
generate_walker_delta(const WalkerDeltaConfig& cfg, double mu, double earth_radius_m);

} // namespace scsp::orbit
