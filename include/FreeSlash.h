#pragma once
#include "ContactPath.h"
// 自由揮砍只驅動一把獨立虛擬劍，沿用角色揮砍的兩種接觸模型。
struct FreeSlash {
  Paths paths{};
  Blade blade{};
  V last{};
  bool active = false;
  void step(std::array<Mesh, 2> &models, V direction, bool held, double cap);
};
