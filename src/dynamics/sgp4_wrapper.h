#pragma once
#include "models.h"
#include "io/tle.h"
#include <memory>

namespace scsp::dynamics {

#if SCSP_ENABLE_SGP4
  // magnific0/SGP4 provides SGP4 class in namespace sgp4?
  // We wrap it behind IDynamicsModel-like interface (but SGP4 is not ODE in the same sense).
#endif

// Propagate a TLE using SGP4, return ECI TEME position/velocity in meters and m/s.
bool sgp4_propagate_teme(const scsp::io::Tle& tle, double minutes_from_epoch, StateECI& out);

} // namespace scsp::dynamics
