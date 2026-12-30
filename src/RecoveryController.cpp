#include "RecoveryController.h"

// q=max(0,1−經過秒數/恢復秒數)，smoothstep(q)=q²(3−2q)。
// D_i=max(fresh_i,old_i·smoothstep(q))，新舊凹陷取大值以免重複加深。
double RecoveryController::depth(size_t i) const {
  return std::max(fresh[i], old[i] * remaining * remaining * (3 - 2 * remaining));
}
// 只有命中才重啟恢復計時。揮空時讓舊痕依原進度消退。合併成本 O(N)。
void RecoveryController::finish() {
  if (*std::max_element(fresh.begin(), fresh.end()) <= 0)
    return;
  for (size_t i = 0; i < fresh.size(); i++) {
    old[i] = RecoveryController::depth(i);
    fresh[i] = 0;
  }
  remaining = 1;
}
bool RecoveryController::advance(double dt) {
  if (remaining > 0) {
    remaining = std::max(0., remaining - dt / duration);
    return true;
  }
  return false;
}
void RecoveryController::reset() {
  fresh.assign(fresh.size(), 0);
  old = fresh;
  remaining = 0;
}
double RecoveryController::peak() const {
  double h = 0;
  for (size_t i = 0; i < fresh.size(); i++)
    h = std::max(h, RecoveryController::depth(i));
  return h;
}
