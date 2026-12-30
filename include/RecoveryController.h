#pragma once
#include "Geometry.h"
// fresh 存本次揮砍的最大深度，old 存上次揮砍結束時的深度。
// 兩者都保留未平滑的資料，避免切換顯示模式時產生累積誤差。
struct RecoveryController {
  vector<double> fresh, old;
  double remaining = 0, duration = 1.6;
  explicit RecoveryController(size_t count) : fresh(count), old(count) {}
  double depth(size_t i) const;
  void finish();
  bool advance(double dt);
  void reset();
  double peak() const;
};
