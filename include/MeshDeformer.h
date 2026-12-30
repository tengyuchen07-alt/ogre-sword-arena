#pragma once
#include "Icosphere.h"
#include "RecoveryController.h"
struct Mesh {
  double maxDepth = .3;
  vector<V> u, p, n; // 原始方向、目前位置、光照法向量
  Triangles f;
  RecoveryController recovery;
  bool dirty = true;
  explicit Mesh(int level);
  void stamp(V q, double depth, double radius = .45);
  void update(int passes = 0, bool preservePeak = false);
  void advance(double dt) {
    if (recovery.advance(dt))
      dirty = true;
  }
  void finish() { recovery.finish(); }
  void reset() {
    recovery.reset();
    dirty = true;
  }
  double peak() const { return recovery.peak(); }
};
// 模式 1 對已通過接觸判定的劍刃區段 [a,b] 搜尋最大影響。
void bladeLine(Mesh &m, V a, V b);
