#include "patterns/registry.h"

#include "patterns/AnalogVuPattern.h"
#include "patterns/DiscoBallPattern.h"
#include "patterns/MarbleMazePattern.h"
#include "patterns/NamePlinkoPattern.h"
#include "patterns/OrbitsPattern.h"
#include "patterns/PlasmaPattern.h"
#include "patterns/StarFieldPattern.h"
#include "patterns/TumblePattern.h"
#include "patterns/VuMeterPattern.h"
#include "patterns/partypack/FunMeterPattern.h"

const std::vector<Pattern*>& allPatterns() {
  static OrbitsPattern orbits;
  static PlasmaPattern plasma;
  static DiscoBallPattern discoBall;
  static VuMeterPattern vuMeter;
  static AnalogVuPattern analogVu;
  static StarFieldPattern starField;
  static NamePlinkoPattern namePlinko;
  static TumblePattern tumble;
  static MarbleMazePattern marbleMaze;
  static FunMeterPattern funMeter;

  static const std::vector<Pattern*> patterns = {
      &orbits,
      &plasma,
      &discoBall,
      &vuMeter,
      &analogVu,
      &starField,
      &namePlinko,
      &tumble,
      &marbleMaze,
      &funMeter,
  };
  return patterns;
}
