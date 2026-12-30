#include "FreeSlash.h"
void FreeSlash::step(std::array<Mesh, 2> &models, V direction, bool held, double cap) {
  if (!held || direction.len() < .5) {
    if (active)
      for (auto &m : models)
        m.finish();
    active = false;
    return;
  }
  direction = direction.unit();
  // 劍尖沿球面法線刺入，劍柄向側方傾斜，避免正對鏡頭時只看到劍柄。
  auto pose = [](V u, double radius) {
    Blade b{};
    V tip = u * radius, shaft = (u + u.cross({0, 1, 0}) * .34).unit() * 2.35;
    for (int j = 0; j <= 16; j++)
      b[j] = tip + shaft * (1 - j / 16.);
    return b;
  };
  if (!active) {
    paths = {};
    last = direction;
    blade = pose(direction, 2.03);
    for (auto &m : models)
      m.clearMarks();
    active = true;
  } else if ((direction - last).len() < 1e-7)
    return;
  // 快速拖曳時沿球面細分，不能用穿過球心的長弦連接兩個位置。
  double angle = acos(clamp(last.dot(direction), -1., 1.));
  int n = std::max(1, int(ceil(angle / .045)));
  for (int i = 1; i <= n; i++) {
    double t = double(i) / n;
    V u = angle < 1e-6 ? direction : (last * sin((1 - t) * angle) + direction * sin(t * angle)).unit();
    Blade next = pose(u, 2 - cap);
    processContacts(paths, models, blade, next, 0, 1, 1, 1. / (120 * n));
    blade = next;
  }
  last = direction;
}
