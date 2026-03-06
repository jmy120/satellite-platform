#pragma once
#include "core/types.h"
#include <vector>
#include <unordered_map>
#include <string>

namespace scsp::analysis {

struct VisibilityLink {
  std::string a;
  std::string b;
  bool visible = false;
};

bool line_of_sight_sphere(const scsp::Vec3& r1, const scsp::Vec3& r2, double sphere_radius_m);

double elevation_deg(const scsp::Vec3& sat_ecef, const scsp::Vec3& site_ecef, double lat_deg, double lon_deg);

struct VisibilityStats {
  // key: "a->b", value: fraction visible over samples
  std::unordered_map<std::string, double> fraction_visible;
};

VisibilityStats compute_inter_sat_visibility(
  const std::unordered_map<std::string, std::vector<scsp::EphemerisSample>>& eph,
  double earth_radius_m);

struct GroundVisibilitySample {
  double t_sec = 0;
  std::string sat;
  std::string site;
  bool visible = false;
  double elev_deg = -90;
};

std::vector<GroundVisibilitySample> compute_ground_visibility(
  const std::unordered_map<std::string, std::vector<scsp::EphemerisSample>>& eph,
  std::int64_t epoch_unix,
  const std::vector<scsp::GroundTarget>& sites,
  double min_elev_deg);

} // namespace scsp::analysis
