#include "MeshDeformer.h"
#include "CollisionDetection.h"
#include "NormalCalculator.h"
static int cell(double x) { return clamp(int((x + 1) * 6), 0, 11); }
static int key(int x, int y, int z) { return (x * 12 + y) * 12 + z; }
template <class Fn> static void nearby(const Mesh &m, V q, double radius, Fn visit) {
  for (int x = cell(q.x - radius); x <= cell(q.x + radius); ++x)
    for (int y = cell(q.y - radius); y <= cell(q.y + radius); ++y)
      for (int z = cell(q.z - radius); z <= cell(q.z + radius); ++z)
        for (int i : m.bins[key(x, y, z)])
          visit(i);
}
Mesh::Mesh(int level) : recovery(0) {
  buildIcosphere(level, u, f);
  p.resize(u.size());
  recovery = RecoveryController(u.size());
  bins.resize(1728);
  neighbors.resize(u.size());
  surface.resize(u.size());
  tmp.resize(u.size());
  for (int i = 0; i < (int)u.size(); i++)
    bins[key(cell(u[i].x), cell(u[i].y), cell(u[i].z))].push_back(i);
  for (auto [a, b, c] : f) {
    neighbors[a].push_back(b);
    neighbors[b].push_back(c);
    neighbors[c].push_back(a);
  }
  update();
}
// 核函數 K(d,δ)=min(Amax,max(0,δ))·max(0,1−(d/r)²)²，深度增益為 1。
// d 是半徑 R=2 的球面弧長，r 是影響半徑，δ 是劍刃穿入量。
static double kernel(double d, double depth, double r, double cap) {
  double w = std::max(0., 1 - d * d / (r * r));
  return clamp(depth, 0., cap) * w * w;
}

// 模式 0 透過空間索引只掃描影響範圍附近的候選頂點。
// d=R·acos(uᵢ·q)，超過半徑時先用 cos(r/R) 排除。Dᵢ=maxⱼ K(dᵢⱼ,δⱼ)。
void Mesh::stamp(V q, double depth, double radius) {
  double cutoff = cos(radius / 2);
  nearby(*this, q, radius / 2, [&](int i) {
    double d = u[i].dot(q);
    if (d <= cutoff)
      return;
    double h = kernel(2 * acos(std::min(d, 1.)), depth, radius, maxDepth);
    if (h > recovery.fresh[i]) {
      recovery.fresh[i] = h;
      dirty = true;
    }
  });
}

// 用目前深度重建徑向三角形。Icosphere 子面依父面連續排列，
// 方向在三角形的正錐內才往下找，查詢成本約 O(20+4L)。
double Mesh::radiusAt(V q) const {
  size_t span = f.size() / 20, first = 0;
  for (int branches = 20;; branches = 4) {
    bool found = false;
    for (int j = 0; j < branches; j++) {
      size_t k = first + j * span;
      // 每層前三個子面的第一個頂點就是原父面的三角。
      int a = f[k][0], b = span == 1 ? f[k][1] : f[k + span / 4][0],
          c = span == 1 ? f[k][2] : f[k + span / 2][0];
      V x = u[a], y = u[b], z = u[c];
      double A = q.dot(y.cross(z)), B = q.dot(z.cross(x)), C = q.dot(x.cross(y));
      if (std::min({A, B, C}) < -1e-12)
        continue;
      if (span == 1) {
        // 射線 ρq 與變形三角形相交。三個重心權重和為一。
        return x.dot(y.cross(z)) / (A / (2 - surface[a]) + B / (2 - surface[b]) + C / (2 - surface[c]));
      }
      found = true;
      first = k;
      span /= 4;
      break;
    }
    if (!found)
      return 0;
  }
}
bool Mesh::touches(V q) const {
  double d = q.len();
  return d > .64999 && d < 2 && d < radiusAt(q * (1 / d)) - 1e-9;
}
// 預先建立鄰點表，只處理非零區域；每次都從模擬狀態重建，與繪圖頻率無關。
void Mesh::prepareSurface(bool improved) {
  active.clear();
  for (int i = 0; i < (int)u.size(); i++) {
    surface[i] = recovery.depth(i);
    if (surface[i] > 0)
      active.push_back(i);
  }
  if (!improved || active.empty())
    return;
  for (int pass = 0; pass < 4; pass++) {
    for (int i : active) {
      double sum = 0;
      for (int j : neighbors[i])
        sum += surface[j];
      tmp[i] = .82 * surface[i] + .18 * sum / neighbors[i].size();
    }
    for (int i : active)
      surface[i] = tmp[i];
  }
  // 每塊連通凹痕各自補償，避免遠處的新命中改變舊痕峰值。
  for (int seed : active)
    if (tmp[seed] > 0) {
      vector<int> component{seed};
      tmp[seed] = 0;
      double before = 0, after = 0;
      for (size_t k = 0; k < component.size(); k++) {
        int i = component[k];
        before = std::max(before, recovery.depth(i));
        after = std::max(after, surface[i]);
        for (int j : neighbors[i])
          if (surface[j] > 0 && tmp[j] > 0) {
            component.push_back(j);
            tmp[j] = 0;
          }
      }
      double gain = after > 1e-12 ? before / after : 1;
      for (int i : component)
        surface[i] = std::min(maxDepth, surface[i] * gain);
    }
}
void Mesh::update(int passes, bool preservePeak) {
  prepareSurface(passes > 0 && preservePeak);
  for (size_t i = 0; i < u.size(); i++)
    p[i] = u[i] * (2 - surface[i]);
  calculateNormals(p, u, f, n);
  dirty = false;
}
// 在可見劍段的局部切平面上，求橢圓度量下離頂點最近的位置。
// 沿揮動方向與橫向半徑分別為 A、B，核函數為 max(0,1−x²/A²−y²/B²)²。
// velocity 是一秒的相對位移；速度與入射角只影響寬度，沒有模擬材料力學。
void Mesh::stroke(V a, V b, V velocity, int hand) {
  double lo, hi;
  if (!interval(a, b, lo, hi))
    return;
  V v = b - a;
  double near = clamp(closest(a, b), lo, hi);
  if ((a + v * near).len() < .64999)
    return;
  auto apply = [&](V x, V y) {
    V start = x.unit(), end = y.unit(), mid = (start + end).unit();
    V tangent = velocity - mid * mid.dot(velocity);
    if (tangent.len() < 1e-7)
      tangent = v - mid * mid.dot(v);
    V along = tangent.unit(), across = mid.cross(along);
    double speed = velocity.len(), glance = 1 - std::abs(mid.dot(velocity.unit()));
    double A = .44 + .06 * clamp(speed / 35., 0., 1.), B = .34 + .04 * glance;
    if (!directional || along.len() < .5) {
      A = B = .45;
      along = mid.cross(std::abs(mid.y) < .9 ? V{0, 1, 0} : V{1, 0, 0}).unit();
      across = mid.cross(along);
    }
    V edge = (end - start) * 2;
    double dx = edge.dot(along) / A, dy = edge.dot(across) / B, den = dx * dx + dy * dy;
    double radius = (start - mid).len() + A * .5 + .01;
    double d0 = std::min(maxDepth, 2 - x.len()), d1 = std::min(maxDepth, 2 - y.len());
    nearby(*this, mid, radius, [&](int i) {
      if (u[i].dot(mid) < 1 - radius * radius / 2 || recovery.fresh[i] >= maxDepth)
        return;
      V offset = (u[i] - start) * 2;
      double px = offset.dot(along) / A, py = offset.dot(across) / B;
      double t = den < 1e-14 ? (d0 > d1 ? 0. : 1.) : clamp((px * dx + py * dy) / den, 0., 1.);
      px -= t * dx;
      py -= t * dy;
      double w = 1 - px * px - py * py;
      if (w <= 0)
        return;
      double h = (d0 + (d1 - d0) * t) * w * w;
      if (h > recovery.fresh[i]) {
        recovery.fresh[i] = h;
        dirty = true;
      }
    });
  };
  // 依實際劍長細分，在最近點分段，避免跳過短暫淺觸。
  auto part = [&](double left, double right) {
    int steps = std::max(1, int(std::ceil((right - left) * v.len() / spacing)));
    bool open = false;
    V first, last;
    for (int j = 0; j <= steps; j++) {
      V q = a + v * (left + (right - left) * j / steps);
      if (touches(q)) {
        if (!open) {
          first = q;
          open = true;
        }
        last = q;
        if (marks[hand].size() < 8192)
          marks[hand].push_back(q.unit() * 2);
        if ((last - first).len() > .13) {
          apply(first, last);
          first = last;
        }
      } else if (open) {
        apply(first, last);
        open = false;
      }
    }
    if (open)
      apply(first, last);
  };
  part(lo, near);
  part(near, hi);
}
void bladeLine(Mesh &m, V a, V b) { m.stroke(a, b, {}, 0); }
