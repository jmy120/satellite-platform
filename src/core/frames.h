#pragma once
#include "vec3.h"
#include <cstdint>

namespace scsp::frames {

// Rotate ECI -> ECEF using GMST (approx)
Vec3 eci_to_ecef(const Vec3& r_eci, std::int64_t unix_sec);

// Rotate ECEF -> ECI
Vec3 ecef_to_eci(const Vec3& r_ecef, std::int64_t unix_sec);

} // namespace scsp::frames
