#include "effects/registry.h"

#include "effects/DiscoBallEffect.h"
#include "effects/OrbitsEffect.h"
#include "effects/PlasmaEffect.h"

const std::vector<Effect*>& allEffects() {
  static OrbitsEffect orbits;
  static PlasmaEffect plasma;
  static DiscoBallEffect discoBall;

  static const std::vector<Effect*> effects = {
      &orbits,
      &plasma,
      &discoBall,
  };
  return effects;
}
