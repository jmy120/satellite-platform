#pragma once
#include <string>
#include <cstdint>

namespace scsp::time {

// Parse ISO8601 UTC string like "2026-01-01T00:00:00Z"
std::int64_t parse_utc_to_unix_sec(const std::string& iso_utc);

// Format unix seconds to ISO8601 UTC
std::string unix_sec_to_utc(std::int64_t unix_sec);

// Julian date from unix seconds (UTC approximation, fine for GMST base)
double unix_sec_to_julian_date(std::int64_t unix_sec);

// GMST angle [rad] from unix seconds (approx)
double gmst_rad(std::int64_t unix_sec);

} // namespace scsp::time
