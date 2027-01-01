#include "Icosphere.h"
#include <map>
// 以黃金比例 φ=(1+√5)/2 建立正二十面體。鄰點內積為 1/√5，
// 以 0.4 區隔非鄰點。用 (a×b)·c 的正負決定外向繞序。
// 細分 L 次後 F=20·4^L，N=10·4^L+2。使用有序邊表，時間 O(F log F)。
void buildIcosphere(int level, vector<V> &u, Triangles &f) {
  u.clear();
  f.clear();
  double t = (1 + sqrt(5.)) / 2;
  for (double a : {-1., 1.})
    for (double b : {-t, t})
      for (V q : {V{a, b, 0}, V{0, a, b}, V{b, 0, a}})
        u.push_back(q.unit());
  for (int i = 0; i < 12; i++)
    for (int j = i + 1; j < 12; j++)
      for (int k = j + 1; k < 12; k++) {
        V a = u[i], b = u[j], c = u[k];
        if (std::min({a.dot(b), a.dot(c), b.dot(c)}) > .4)
          f.push_back(a.cross(b).dot(c) > 0 ? std::array<int, 3>{i, j, k} : std::array<int, 3>{i, k, j});
      }
  //Subdivision
  while (level--) {
    std::map<std::pair<int, int>, int> cache;
    // 相鄰三角形共用同一個中點 m=normalize(u_a+u_b)，避免接縫。
    auto mid = [&](int a, int b) {
      auto &id = cache[std::minmax(a, b)];
      if (!id) {
        id = int(u.size());
        u.push_back((u[a] + u[b]).unit());
      }
      return id;
    };
    auto prev = f;
    f.clear();
    for (auto [a, b, c] : prev) {
      int x = mid(a, b), y = mid(b, c), z = mid(c, a);
      f.insert(f.end(), {{a, x, z}, {b, y, x}, {c, z, y}, {x, y, z}});
    }
  }
}
