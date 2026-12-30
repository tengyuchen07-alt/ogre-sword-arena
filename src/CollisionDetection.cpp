#include "CollisionDetection.h"

// Q(t)=a+t v，v=b−a。令 |Q(t)|² 的導數為零，得 t=−(a·v)/(v·v)。
// 端點重合時分子為零，分母下限可避免 0/0。三個查詢皆為 O(1)。
double closest(V a, V b) {
  V v = b - a;
  return clamp(-a.dot(v) / std::max(v.dot(v), 1e-20), 0., 1.);
}
// |a+t v|²=R² 展開為 A t²+2B t+C=0，根為 (−B±√(B²−AC))/A。
// 與 [0,1] 取交集，可抓到兩端在球外、中間穿入球內的快速移動。
bool interval(V a, V b, double &l, double &h, double radius) {
  V v = b - a;
  double A = v.dot(v), B = a.dot(v), C = a.dot(a) - radius * radius, D = B * B - A * C;
  l = 0;
  h = 1;
  if (A < 1e-18)
    return C < 0;
  if (D <= 1e-12 * A)
    return false;
  l = std::max(0., (-B - sqrt(D)) / A);
  h = std::min(1., (-B + sqrt(D)) / A);
  return h > l;
}
// 先移到首次碰撞點，再將剩餘位移投影到切線，v_t=v−(v·n)n。
// 單步移動再大也會先查詢整段路徑，避免直接穿過禁入區。
V moveRoot(V p, V v, double radius) {
  double l, h;
  if (!interval(p, p + v, l, h, radius))
    return p + v;
  V n = (p + v * l).unit();
  return n * radius + (v - n * v.dot(n)) * (1 - l);
}
