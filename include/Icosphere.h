#pragma once
#include "Geometry.h"
using Triangles = vector<std::array<int, 3>>;
// 建立共用頂點的封閉球面，輸出原始單位方向與逆時針三角形索引。
void buildIcosphere(int level, vector<V> &u, Triangles &f);
