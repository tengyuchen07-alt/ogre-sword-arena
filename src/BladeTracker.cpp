#include "BladeTracker.h"
#include <Ogre.h>
#include <OgreTagPoint.h>
namespace O = Ogre;
static V vec(O::Vector3 a) { return {a.x, a.y, a.z}; }
// Qⱼ=M_target⁻¹ M_tag (B+j(T−B)/16)。球心在世界原點，目標變換為單位矩陣。
// TagPoint 已含角色的世界變換。先變換劍根 B、劍尖 T，再做等距線性插值。
// 兩端座標取自 Sword.mesh 的護手外緣與劍尖，直線近似彎曲的劍刃。
Blade sampleBlades(O::TagPoint *const (&tag)[2]) {
  Blade out;
  for (int i = 0; i < 2; i++) {
    auto m = tag[i]->_getFullTransform();
    V a = vec(m * O::Vector3(0, 0, .86)), b = vec(m * O::Vector3(0, .684635, 5.51631));
    for (int j = 0; j < 17; j++)
      out[i * 17 + j] = a + (b - a) * (j / 16.);
  }
  return out;
}
