#pragma once
#include "Icosphere.h"
#include "RecoveryController.h"
struct Mesh {
  double maxDepth = .3;
  vector<V> u, p, n; // 原始方向、目前位置、光照法向量
  Triangles f;
  RecoveryController recovery;
  bool dirty = true;
  // 靜態球面空間索引，每個方向依座標落在 12³ 個格子之一。
  vector<vector<int>> bins, neighbors;
  vector<double> surface, tmp;
  vector<int> active;
  void prepareSurface(bool improved);
  double radiusAt(V direction) const;
  bool touches(V q) const;
  void stroke(V a, V b, V velocity, int hand);
  std::array<vector<V>, 2> marks;
  bool directional = true;
  double spacing = .06;
  void clearMarks() {
    for (auto &m : marks)
      m.clear();
  }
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
    clearMarks();
    surface.assign(u.size(), 0);
    dirty = true;
  }
  double peak() const { return recovery.peak(); }
};
// 模式 1 對已通過接觸判定的劍刃區段 [a,b] 搜尋最大影響。
void bladeLine(Mesh &m, V a, V b);
