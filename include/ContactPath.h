#pragma once
#include "BladeTracker.h"
#include "MeshDeformer.h"
#include <functional>
// 每個取樣點獨立保存接觸狀態，揮砍開始時重設，避免跨劍或跨空隙連線。
struct Run {
  enum State { Outside, Contact, Blocked } state = Outside;
  int id = 0;
  bool gapActive = false; // 相鄰兩點都在球外時，記住中間劍段是否已合法進入。
  V prev;
  double depth = 0, next = .1125;
  using Emit = std::function<void(V, double, double)>;
  // 回傳本子步內可安全掃掠的截止比例，0 表示整段封鎖。
  // 此值與步末狀態分開，即使本步已出球也不能重用穿越核心後的路徑。
  double step(V a, V b, const Emit &emit);
};
using Paths = std::array<Run, 34>;
// [l,h] 是當前子步與有效攻擊時段的交集，回傳新增的接觸樣本數。
int processContacts(Paths &runs, std::array<Mesh, 2> &models, const Blade &prev, const Blade &b,
                    double l, double h, int hands = 3, double seconds = 1. / 120);
