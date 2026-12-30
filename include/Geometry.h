#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
using std::clamp;
using std::vector;

// 球心為原點，長度以場景單位表示。a·b = |a||b|cosθ，a×b 垂直於兩向量。
// 單位化 v̂ = v/|v|。向量接近零時回傳零向量，避免除以零。
struct V {
  double x = 0, y = 0, z = 0;
  V operator+(V b) const { return {x + b.x, y + b.y, z + b.z}; }
  V operator-(V b) const { return {x - b.x, y - b.y, z - b.z}; }
  V operator*(double s) const { return {x * s, y * s, z * s}; }
  double dot(V b) const { return x * b.x + y * b.y + z * b.z; }
  V cross(V b) const { return {y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x}; }
  double len() const { return sqrt(dot(*this)); }
  V unit() const { return len() > 1e-10 ? *this * (1 / len()) : V{}; }
};
