#include "Swing.h"
int traceSwing(CharacterController &hero, V root, double yaw, int attack, double old, double now,
               const Windows &windows, int hands, Paths &runs, std::array<Mesh, 2> &models,
               const Blade &previous, const Blade &current, int minSteps) {
  double len = hero.length(attack);
  vector<double> cuts{old, now};
  for (auto w : windows[attack])
    for (double t : {w.begin * len, w.end * len})
      if (t > old && t < now)
        cuts.push_back(t);
  std::sort(cuts.begin(), cuts.end());
  int total = 0;
  for (size_t i = 1; i < cuts.size(); i++) {
    double a = cuts[i - 1], b = cuts[i];
    if (b - a < 1e-10)
      continue;
    int mask = 0;
    for (int j = 0; j < 2; j++) {
      auto w = windows[attack][j];
      double mid = (a + b) / (2 * len);
      if (mid >= w.begin && mid < w.end)
        mask |= (1 << j);
    }
    mask &= hands;
    if (!mask)
      continue;
    Blade start = a == old ? previous : hero.pose(root, yaw, attack, a);
    Blade end = b == now ? current : hero.pose(root, yaw, attack, b);
    double angle = 0, travel = 0;
    for (int j : {0, 17}) {
      V x = (start[j + 16] - start[j]).unit(), y = (end[j + 16] - end[j]).unit();
      angle = std::max(angle, acos(clamp(x.dot(y), -1., 1.)));
      travel = std::max(travel, (start[j + 16] - end[j + 16]).len());
    }
    // 每段約 0.12 弧度或 0.40 位移上限，細分後的接觸再依位移補點。
    int n = std::max(minSteps, clamp(int(ceil(std::max(angle / .12, travel / .40))), 1, 12));
    for (int k = 1; k <= n; k++) {
      Blade next = k == n ? end : hero.pose(root, yaw, attack, a + (b - a) * k / n);
      total += processContacts(runs, models, start, next, 0, 1, mask, (b - a) / n);
      start = next;
    }
  }
  // 還原渲染用的步末姿勢，避免中間取樣改變動畫顯示。
  hero.pose(root, yaw, attack, now);
  return total;
}
