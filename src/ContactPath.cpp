#include "ContactPath.h"
#include "CollisionDetection.h"
double Run::step(V a, V b, const Emit &emit) {
  // 掃掠包圍盒與球體包圍盒不相交時，省略二次方程式。
  const bool blockedAtStart = state == Blocked;
  double lo, hi;
  for (auto [x, y] : {std::pair{a.x, b.x}, {a.y, b.y}, {a.z, b.z}})
    if (std::min(x, y) > 2 || std::max(x, y) < -2) {
      state = Outside;
      return blockedAtStart ? 0. : 1.;
    }
  if (!interval(a, b, lo, hi)) {
    state = Outside;
    return blockedAtStart ? 0. : 1.;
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
  double safeUntil = state == Blocked ? 0. : (guard ? gl : 1.);
  if (state == Contact && end >= lo) {
    double last = lo;
    for (double t : {clamp(closest(a, b), lo, end), end}) {
      // δ=max(0,R−|Q|)，球面投影 C=R·normalize(Q)，保留最近點與終點。
      V q = a + v * t, u = q.unit();
      double d = std::max(0., 2 - q.len());
      double angle = acos(clamp(prev.dot(u), -1., 1.));
      if (angle > 3.1415 || q.len() < .64999) {
        state = Blocked;
        safeUntil = last;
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
  return safeUntil;
}
int processContacts(Paths &runs, std::array<Mesh, 2> &models, const Blade &prev, const Blade &b,
                    double l, double h, int hands, double seconds) {
  if (l >= h)
    return 0;
  // 窄相使用這個模擬子步開始時的表面，與上一個繪圖幀無關。
  for (int k = 0; k < 2; k++)
    models[k].prepareSurface(k == 1);
  int count = 0;
  std::array<bool, 34> valid{};
  std::array<double, 34> safeUntil{};
  for (int i = 0; i < 34; i++) {
    if (!(hands & (1 << (i / 17))))
      continue;
    V v = b[i] - prev[i];
    safeUntil[i] = runs[i].step(prev[i] + v * l, prev[i] + v * h, [&](V u, double d, double) {
      // 模式 0 只用每把劍的偶數點，對應 B+j(T−B)/8。
      if ((i % 17) % 2 == 0 && models[0].touches(u * (2 - d))) {
        models[0].stamp(u, d);
        models[0].marks[i / 17].push_back(u * 2);
      }
      valid[i] = true;
      count++;
    });
  }
  auto point = [&](int i, double t) { return prev[i] + (b[i] - prev[i]) * t; };
  // 模式 1 只合併同一把劍的相鄰有效區段。按端點最大位移分割時間，
  // 子步數=max(2,ceil(位移/0.045))。時間仍離散，並非精確連續碰撞。
  for (int base : {0, 17}) {
    if (!(hands & (1 << (base / 17))))
      continue;
    int end = base + 16;
    // 即使兩端軌跡都沒穿入，也要查詢相鄰點間的整條中心線。
    // 以移動量限制子區間，在距離的局部極小值補查，不能跨核心保護或起始重疊。
    for (int i = base; i < end; i++) {
      bool continuing = runs[i].gapActive;
      runs[i].gapActive = false;
      if (safeUntil[i] < 1 || safeUntil[i + 1] < 1)
        continue;
      V va = b[i] - prev[i], vb = b[i + 1] - prev[i + 1];
      auto distance = [&](double t) {
        V x = point(i, t), y = point(i + 1, t);
        return (x + (y - x) * closest(x, y)).len();
      };
      double travel = std::max(va.len(), vb.len()) * (h - l);
      if (distance(l) > 2 + travel)
        continue;
      if (valid[i] || valid[i + 1]) {
        runs[i].gapActive = distance(h) < 2;
        continue;
      }
      if (!continuing && distance(l) < 2 - 1e-8)
        continue;
      runs[i].gapActive = distance(h) < 2;
      int n = std::max(1, int(std::ceil(travel / .08)));
      for (int j = 0; j < n; j++) {
        double left = l + (h - l) * j / n, right = l + (h - l) * (j + 1) / n;
        if (distance(left) > 2 + travel / n)
          continue;
        double t = right;
        for (int k = 0; k < 10; k++) {
          double x = (2 * left + right) / 3, y = (left + 2 * right) / 3;
          if (distance(x) < distance(y))
            right = y;
          else
            left = x;
        }
        if (distance(left) < distance(t))
          t = left;
        if (distance(t) < 2 - 1e-9)
          models[1].stroke(point(i, t), point(i + 1, t), (va + vb) * (.5 / seconds), base / 17);
      }
    }
    for (int a = base; a < end;) {
      auto active = [&](int j) {
        return (valid[j] || valid[j + 1]) && safeUntil[j] > 0 && safeUntil[j + 1] > 0;
      };
      if (!active(a)) {
        ++a;
        continue;
      }
      int z = a + 1;
      // 兩端有任一端進入核心就截斷該小段。完整時段才合併，避免影響其他劍段。
      const double stop = std::min(safeUntil[a], safeUntil[z]);
      const double span = (h - l) * stop;
      while (stop == 1. && z < end && active(z) && safeUntil[z + 1] == 1.)
        ++z;
      double travel = std::max((b[a] - prev[a]).len(), (b[z] - prev[z]).len()) * span;
      int steps = std::max(2, int(std::ceil(travel / .045)));
      for (int j = 0; j <= steps; j++) {
        double t = l + span * j / steps;
        V velocity = ((b[a] - prev[a]) + (b[z] - prev[z])) * (.5 / seconds);
        models[1].stroke(point(a, t), point(z, t), velocity, base / 17);
      }
      a = z;
    }
  }
  return count;
}
