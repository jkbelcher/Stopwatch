#include "patterns/registry.h"

#include "patterns/DiscoBallPattern.h"
#include "patterns/OrbitsPattern.h"
#include "patterns/PlasmaPattern.h"

const std::vector<Pattern*>& allPatterns() {
  static OrbitsPattern orbits;
  static PlasmaPattern plasma;
  static DiscoBallPattern discoBall;

  static const std::vector<Pattern*> patterns = {
      &orbits,
      &plasma,
      &discoBall,
  };
  return patterns;
}
