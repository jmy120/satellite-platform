#include "sgp4_wrapper.h"
#include "core/constants.h"

#if SCSP_ENABLE_SGP4
#include "SGP4.h"
#include "Tle.h"
#include "Eci.h"
#include "Vector.h"
#endif

#include <cmath>

namespace scsp::dynamics {

bool sgp4_propagate_teme(const scsp::io::Tle& tle, double minutes_from_epoch, StateECI& out){
#if SCSP_ENABLE_SGP4
  try {
    libsgp4::Tle tleObj(tle.name, tle.line1, tle.line2);
    libsgp4::SGP4 sgp4(tleObj);
    libsgp4::Eci eci = sgp4.FindPosition(minutes_from_epoch);

    libsgp4::Vector pos = eci.Position();
    libsgp4::Vector vel = eci.Velocity();

    out.r_m = {pos.x * 1000.0, pos.y * 1000.0, pos.z * 1000.0};
    out.v_mps = {vel.x * 1000.0, vel.y * 1000.0, vel.z * 1000.0};
    return true;
  } catch(...) {
    return false;
  }
#else
  (void)tle; (void)minutes_from_epoch; (void)out;
  return false;
#endif
}

} // namespace scsp::dynamics