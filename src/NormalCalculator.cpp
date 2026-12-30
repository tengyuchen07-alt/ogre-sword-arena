#include "NormalCalculator.h"

// 面法向量 N_f=(p_b−p_a)×(p_c−p_a)，長度等於兩倍面積。
// n_i=normalize(Σ N_f)，累加前不正規化，讓大面有較高權重。
// 退化面貢獻為零，總和近零時使用原始方向。時間 O(N+F)。
void calculateNormals(const vector<V> &p, const vector<V> &u, const Triangles &f, vector<V> &n) {
  n.assign(p.size(), V{});
  for (auto [a, b, c] : f) {
    V v = (p[b] - p[a]).cross(p[c] - p[a]);
    for (int i : {a, b, c})
      n[i] = n[i] + v;
  }
  for (size_t i = 0; i < u.size(); i++)
    n[i] = n[i].len() > 1e-10 ? n[i].unit() : u[i];
}
