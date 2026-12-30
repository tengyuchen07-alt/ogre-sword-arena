#pragma once
#include "Geometry.h"
// 線段 a→b 上離球心最近的位置參數，回傳值介於 0 與 1。
double closest(V a, V b);
// 回傳嚴格位於球內的參數區間。只有相切時不算命中。
bool interval(V a, V b, double &l, double &h, double radius = 2);
// 在 XZ 平面限制角色根節點，保留沿圓周切線的移動。
V moveRoot(V p, V v, double radius);
