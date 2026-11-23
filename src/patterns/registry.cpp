#include "patterns/registry.h"

#include "patterns/AnalogVuPattern.h"
#include "patterns/DiscoBallPattern.h"
#include "patterns/OrbitsPattern.h"
#include "patterns/PlasmaPattern.h"
#include "patterns/VuMeterPattern.h"

const std::vector<Pattern*>& allPatterns() {
  static OrbitsPattern orbits;
  static PlasmaPattern plasma;
  static DiscoBallPattern discoBall;
  static VuMeterPattern vuMeter;
  static AnalogVuPattern analogVu;

  static const std::vector<Pattern*> patterns = {
      &orbits,
      &plasma,
      &discoBall,
      &vuMeter,
      &analogVu,
  };
  return patterns;
}
