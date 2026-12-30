#pragma once
#include "CharacterController.h"
#include "ContactPath.h"
struct Window {
  double begin, end;
};
using Windows = std::array<std::array<Window, 2>, 2>;
// 在動作有效邊界直接取骨架姿勢，補查旋轉中的中間姿勢。
int traceSwing(CharacterController &hero, V root, double yaw, int attack, double old, double now,
               const Windows &windows, int hands, Paths &runs, std::array<Mesh, 2> &models,
               const Blade &previous, const Blade &current, int minSteps = 1);
