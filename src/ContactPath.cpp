#include "ContactPath.h"
#include "CollisionDetection.h"
void Run::step(V a, V b, const Emit &emit) {
  // 掃掠包圍盒與球體包圍盒不相交時，省略二次方程式。
  double lo, hi;
  for (auto [x, y] : {std::pair{a.x, b.x}, {a.y, b.y}, {a.z, b.z}})
    if (std::min(x, y) > 2 || std::max(x, y) < -2) {
      state = Outside;
      return;
    }
  if (!interval(a, b, lo, hi)) {
    state = Outside;
    return;
  }
  V v = b - a;
  if (state == Outside) {
    if (a.len() < 2 - 1e-7)
      state = Blocked;
    else {
      state = Contact;
      id++;
      prev = (a + v * lo).unit();
      depth = 0;
      next = .1125;
    }
  }
  // 進入半徑 0.65 的核心就阻擋到出球，防止投影方向翻轉造成背面假痕。
  double gl, gh;
  bool guard = interval(a, b, gl, gh, .65);
  double end = guard ? gl : hi;
  if (state == Contact && end >= lo) {
    double last = lo;
    for (double t : {clamp(closest(a, b), lo, end), end}) {
      // δ=max(0,R−|Q|)，球面投影 C=R·normalize(Q)，保留最近點與終點。
      V q = a + v * t, u = q.unit();
      double d = std::max(0., 2 - q.len());
      double angle = acos(clamp(prev.dot(u), -1., 1.));
      if (angle > 3.1415 || q.len() < .64999) {
        state = Blocked;
        break;
      }
      // 弧長 L=Rθ；沿同一段持續累計間距 r/4=0.1125。
      // SLERP(s)=[sin((1−s)θ)u₀+sin(sθ)u₁]/sinθ，深度則線性插值。
      if (angle > 1e-8) {
        for (; next <= 2 * angle; next += .1125) {
          double s = next / (2 * angle);
          V dir = (prev * sin((1 - s) * angle) + u * sin(s * angle)) * (1 / sin(angle));
          double h = depth + (d - depth) * s;
          if (h > 1e-8)
            emit(dir, h, last + s * (t - last));
        }
        next -= 2 * angle;
      }
      if (d > 1e-8 && (t > last || d != depth))
        emit(u, d, t);
      prev = u;
      depth = d;
      last = t;
    }
  }
  if (guard)
    state = Blocked;
  if (b.len() >= 2)
    state = Outside;
}
int processContacts(Paths &runs, std::array<Mesh, 2> &models, const Blade &prev, const Blade &b,
                    double l, double h) {
  int count = 0;
  std::array<bool, 34> valid{};
  for (int i = 0; i < 34; i++) {
    V v = b[i] - prev[i];
    runs[i].step(prev[i] + v * l, prev[i] + v * h, [&](V u, double d, double) {
      // 模式 0 只用每把劍的偶數點，對應 B+j(T−B)/8。
      if ((i % 17) % 2 == 0)
        models[0].stamp(u, d);
      valid[i] = true;
      count++;
    });
  }
  auto point = [&](int i, double t) { return prev[i] + (b[i] - prev[i]) * t; };
  // 模式 1 只合併同一把劍的相鄰有效區段。按端點最大位移分割時間，
  // 子步數=max(2,ceil(位移/0.045))。時間仍離散，並非精確連續碰撞。
  for (int base : {0, 17}) {
    int end = base + 16;
    for (int a = base; a < end;) {
      auto active = [&](int j) {
        return (valid[j] || valid[j + 1]) && runs[j].state != Run::Blocked &&
               runs[j + 1].state != Run::Blocked;
      };
      if (!active(a)) {
        ++a;
        continue;
      }
      int z = a + 1;
      while (z < end && active(z))
        ++z;
      double travel = std::max((b[a] - prev[a]).len(), (b[z] - prev[z]).len()) * (h - l);
      int steps = std::max(2, int(std::ceil(travel / .045)));
      for (int j = 0; j <= steps; j++) {
        double t = l + (h - l) * j / steps;
        bladeLine(models[1], point(a, t), point(z, t));
      }
      a = z;
    }
  }
  return count;
}
