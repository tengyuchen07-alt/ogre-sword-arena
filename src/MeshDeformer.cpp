#include "MeshDeformer.h"
#include "CollisionDetection.h"
#include "NormalCalculator.h"
Mesh::Mesh(int level) : recovery(0) {
  buildIcosphere(level, u, f);
  p.resize(u.size());
  recovery = RecoveryController(u.size());
  update();
}
// 核函數 K(d,δ)=min(Amax,max(0,δ))·max(0,1−(d/r)²)²，深度增益為 1。
// d 是半徑 R=2 的球面弧長，r 是影響半徑，δ 是劍刃穿入量。
static double kernel(double d, double depth, double r, double cap) {
  double w = std::max(0., 1 - d * d / (r * r));
  return clamp(depth, 0., cap) * w * w;
}

// 模式 0 每個接觸樣本掃描 N 個頂點，K 個樣本共 O(NK)。
// d=R·acos(uᵢ·q)，超過半徑時先用 cos(r/R) 排除。Dᵢ=maxⱼ K(dᵢⱼ,δⱼ)。
void Mesh::stamp(V q, double depth, double radius) {
  double cutoff = cos(radius / 2);
  for (size_t i = 0; i < u.size(); ++i) {
    double d = u[i].dot(q);
    if (d <= cutoff)
      continue;
    double h = kernel(2 * acos(std::min(d, 1.)), depth, radius, maxDepth);
    if (h > recovery.fresh[i]) {
      recovery.fresh[i] = h;
      dirty = true;
    }
  }
}
void Mesh::update(int passes, bool preservePeak) {
  vector<double> field(u.size());
  for (size_t i = 0; i < u.size(); i++)
    field[i] = recovery.depth(i);
  // 模式 0 不平滑。模式 1 對顯示副本做四輪受限 Laplacian 平滑。
  // Dᵢ′=0.4Dᵢ+0.6ΣDⱼ/|N(i)|。每輪先算完所有鄰點和，再一起更新。
  // 封閉球面每條邊都有兩個相反方向，每個鄰點恰好累加一次。
  for (int pass = 0; pass < passes; pass++) {
    vector<double> sum(u.size());
    vector<int> count(u.size());
    for (auto [a, b, c] : f)
      for (auto [i, j] : {std::pair{a, b}, {b, c}, {c, a}}) {
        sum[i] += field[j];
        count[i]++;
      }
    for (size_t i = 0; i < u.size(); i++)
      // 零深度頂點固定不動，避免凹痕擴散到原始影響區外。
      if (field[i] > 0)
        field[i] = .4 * field[i] + .6 * sum[i] / count[i];
  }
  // 全域增益 G=max(D原始)/max(D平滑)，保留本次峰值，淺痕不會強制加深到上限。
  if (preservePeak) {
    double filtered = *std::max_element(field.begin(), field.end());
    if (filtered > 1e-12) {
      double gain = peak() / filtered;
      for (double &d : field)
        d = std::min(maxDepth, d * gain);
    }
  }
  for (size_t i = 0; i < u.size(); i++) {
    // pᵢ′=(R−Dᵢ)uᵢ，每次從原始方向重建，不累積座標誤差。
    p[i] = u[i] * (2 - field[i]);
  }
  calculateNormals(p, u, f, n);
  dirty = false;
}

// 模式 1 在球內線段 Q(t)=a+tv 上近似求 max K(d(t),2−|Q(t)|)。
// 以端點的角平分方向及半角加 r/R 建立包圍圓錐，先排除不受影響的頂點。
void bladeLine(Mesh &m, V a, V b) {
  double lo, hi;
  if (!interval(a, b, lo, hi))
    return;
  V v = b - a;
  double near = clamp(closest(a, b), lo, hi);
  if ((a + v * near).len() <= .65)
    return;
  const double aa = a.dot(a), av = a.dot(v), vv = v.dot(v);
  const double cutoff = cos(.45 / 2);
  V A = (a + v * lo).unit(), B = (a + v * hi).unit(), axis = (A + B).unit();
  double bound = cos(acos(clamp(axis.dot(A), -1., 1.)) + .225);
  for (size_t i = 0; i < m.u.size(); i++) {
    V u = m.u[i];
    if (u.dot(axis) < bound || m.recovery.fresh[i] >= m.maxDepth)
      continue;
    // 令 cosθ(t)=u·Q(t)/|Q(t)| 的導數為零，求夾角最小的候選點。
    // t=((u·v)(a·a)−(u·a)(a·v))/((u·a)(v·v)−(u·v)(a·v))。
    double ua = u.dot(a), uv = u.dot(v), den = ua * vv - uv * av;
    double t = den > 1e-14 ? clamp((uv * aa - ua * av) / den, lo, hi) : (u.dot(A) > u.dot(B) ? lo : hi);
    auto value = [&](double x) {
      V q = a + v * x;
      double length = q.len(), cosine = u.dot(q) / length;
      return cosine <= cutoff ? 0. : kernel(2 * acos(std::min(1., cosine)), 2 - length, .45, m.maxDepth);
    };
    // 在夾角最小與穿入最深的位置間做最多七次三分搜尋。每段 O(N)，結果為近似值。
    double best = value(t);
    if (best == 0 && u.dot((a + v * t).unit()) <= cutoff)
      continue;
    double l = std::min(t, near), h = std::max(t, near);
    best = std::max(best, value(near));
    for (int j = 0; j < 7 && h - l > 1e-6 && best < m.maxDepth; j++) {
      double x = l + (h - l) / 3, y = h - (h - l) / 3, dx = value(x), dy = value(y);
      best = std::max({best, dx, dy});
      if (dx >= dy)
        h = y;
      else
        l = x;
    }
    if (best > m.recovery.fresh[i]) {
      m.recovery.fresh[i] = best;
      m.dirty = true;
    }
  }
}
