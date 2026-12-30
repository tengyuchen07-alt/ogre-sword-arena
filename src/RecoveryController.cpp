#include "RecoveryController.h"

// q=max(0,1−經過秒數/恢復秒數)，smoothstep(q)=q²(3−2q)。
// D_i=max(fresh_i,old_i·smoothstep(q))，新舊凹陷取大值以免重複加深。
double RecoveryController::depth(size_t i) const {
  double remaining = life[i];
  return std::max(fresh[i], old[i] * remaining * remaining * (3 - 2 * remaining));
}
// 只有命中才重啟恢復計時。揮空時讓舊痕依原進度消退。合併成本 O(N)。
void RecoveryController::finish() {
  if (*std::max_element(fresh.begin(), fresh.end()) <= 0)
    return;
  for (size_t i = 0; i < fresh.size(); i++) {
    // 只有真正加深的位置重啟恢復，另一把劍或遠處的舊痕維持原時間軸。
    if (fresh[i] > 0 && fresh[i] >= depth(i)) {
      old[i] = fresh[i];
      life[i] = 1;
    }
    fresh[i] = 0;
  }
}
bool RecoveryController::advance(double dt) {
  if (persistent)
    return false;
  bool changed = false;
  for (double &q : life)
    if (q > 0) {
      q = std::max(0., q - dt / duration);
      changed = true;
    }
  return changed;
}
void RecoveryController::reset() {
  fresh.assign(fresh.size(), 0);
  old = fresh;
  life.assign(fresh.size(), 0);
}
double RecoveryController::peak() const {
  double h = 0;
  for (size_t i = 0; i < fresh.size(); i++)
    h = std::max(h, RecoveryController::depth(i));
  return h;
}
