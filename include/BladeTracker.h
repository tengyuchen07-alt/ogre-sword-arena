#pragma once
#include "Geometry.h"
namespace Ogre {
class TagPoint;
}
using Blade = std::array<V, 34>;
// 前 17 點為左劍，後 17 點為右劍。呼叫前須先更新骨架。
Blade sampleBlades(Ogre::TagPoint *const (&tag)[2]);
