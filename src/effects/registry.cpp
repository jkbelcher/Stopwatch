#include "effects/registry.h"

#include "effects/OrbitsEffect.h"
#include "effects/PlasmaEffect.h"

const std::vector<Effect*>& allEffects() {
  static OrbitsEffect orbits;
  static PlasmaEffect plasma;

  static const std::vector<Effect*> effects = {
      &orbits,
      &plasma,
  };
  return effects;
}
