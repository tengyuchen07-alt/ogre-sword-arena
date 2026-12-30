#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <map>
#include <vector>
using std::clamp;
using std::vector;
double kernel(double d, double depth, double r = .45, double cap = .3) {
  double w = std::max(0., 1 - d * d / (r * r));
  return clamp(depth, 0., cap) * w * w;
}
struct V {
  double x = 0, y = 0, z = 0;
  V operator+(V b) const { return {x + b.x, y + b.y, z + b.z}; }
  V operator-(V b) const { return {x - b.x, y - b.y, z - b.z}; }
  V operator*(double s) const { return {x * s, y * s, z * s}; }
  double dot(V b) const { return x * b.x + y * b.y + z * b.z; }
  V cross(V b) const {
    return {y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x};
  }
  double len() const { return sqrt(dot(*this)); }
  V unit() const { return len() > 1e-10 ? *this * (1 / len()) : V{}; }
};
double closest(V a, V b) {
  V v = b - a;
  return clamp(-a.dot(v) / std::max(v.dot(v), 1e-20), 0., 1.);
}
bool interval(V a, V b, double &l, double &h, double radius = 2) {
  V v = b - a;
  double A = v.dot(v), B = a.dot(v), C = a.dot(a) - radius * radius,
         D = B * B - A * C;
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
V moveRoot(V p, V v, double radius) {
  double l, h;
  if (!interval(p, p + v, l, h, radius))
    return p + v;
  V n = (p + v * l).unit();
  return n * radius + (v - n * v.dot(n)) * (1 - l);
}
struct Mesh {
  double maxDepth = .3;
  vector<V> u, p, n;
  vector<std::array<int, 3>> f;
  vector<double> fresh, old;
  double remaining = 0, duration = 1.6;
  bool dirty = true;
  Mesh(int level) {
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
            f.push_back(a.cross(b).dot(c) > 0 ? std::array<int, 3>{i, j, k}
                                              : std::array<int, 3>{i, k, j});
        }
    while (level--) {
      std::map<std::pair<int, int>, int> cache;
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
    p = n = u;
    fresh.resize(u.size());
    old = fresh;
    update();
  }
  void stamp(V q, double depth, double radius = .45) {
    double cutoff = cos(radius / 2);
    for (size_t i = 0; i < u.size(); ++i) {
      double d = u[i].dot(q);
      if (d <= cutoff)
        continue;
      double h = kernel(2 * acos(std::min(d, 1.)), depth, radius, maxDepth);
      if (h > fresh[i]) {
        fresh[i] = h;
        dirty = true;
      }
    }
  }
  double depth(size_t i) const {
    return std::max(fresh[i],
                    old[i] * remaining * remaining * (3 - 2 * remaining));
  }
  void finish() {
    if (*std::max_element(fresh.begin(), fresh.end()) <= 0)
      return;
    for (size_t i = 0; i < u.size(); i++) {
      old[i] = depth(i);
      fresh[i] = 0;
    }
    remaining = 1;
  }
  void advance(double dt) {
    if (remaining > 0) {
      remaining = std::max(0., remaining - dt / duration);
      dirty = true;
    }
  }
  void reset() {
    fresh.assign(u.size(), 0);
    old = fresh;
    remaining = 0;
    dirty = true;
  }
  double peak() const {
    double h = 0;
    for (size_t i = 0; i < u.size(); i++)
      h = std::max(h, depth(i));
    return h;
  }
  void update(int passes = 0, bool preservePeak = false) {
    vector<double> field(u.size());
    for (size_t i = 0; i < u.size(); i++)
      field[i] = depth(i);
    // Filter the displayed depth only. Switching modes never edits contact
    // history.
    for (int pass = 0; pass < passes; pass++) {
      vector<double> sum(u.size());
      vector<int> count(u.size());
      for (auto [a, b, c] : f)
        for (auto [i, j] : {std::pair{a, b}, {b, c}, {c, a}}) {
          sum[i] += field[j];
          count[i]++;
        }
      for (size_t i = 0; i < u.size(); i++)
        // Zero-depth vertices form a fixed boundary throughout all passes.
        if (field[i] > 0)
          field[i] = .4 * field[i] + .6 * sum[i] / count[i];
    }
    if (preservePeak) {
      double filtered = *std::max_element(field.begin(), field.end());
      if (filtered > 1e-12) {
        double gain = peak() / filtered;
        for (double &d : field)
          d = std::min(maxDepth, d * gain);
      }
    }
    for (size_t i = 0; i < u.size(); i++) {
      p[i] = u[i] * (2 - field[i]);
      n[i] = {};
    }
    for (auto [a, b, c] : f) {
      V v = (p[b] - p[a]).cross(p[c] - p[a]);
      for (int i : {a, b, c})
        n[i] = n[i] + v;
    }
    for (size_t i = 0; i < u.size(); i++)
      n[i] = n[i].len() > 1e-10 ? n[i].unit() : u[i];
    dirty = false;
  }
};
struct Run {
  enum State { Outside, Contact, Blocked } state = Outside;
  int id = 0;
  V prev;
  double depth = 0, next = .1125;
  template <class Emit> void step(V a, V b, Emit emit) {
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
    double gl, gh;
    bool guard = interval(a, b, gl, gh, .65);
    double end = guard ? gl : hi;
    if (state == Contact && end >= lo) {
      double last = lo;
      for (double t : {clamp(closest(a, b), lo, end), end}) {
        V q = a + v * t, u = q.unit();
        double d = std::max(0., 2 - q.len());
        double angle = acos(clamp(prev.dot(u), -1., 1.));
        if (angle > 3.1415 || q.len() < .64999) {
          state = Blocked;
          break;
        }
        if (angle > 1e-8) {
          for (; next <= 2 * angle; next += .1125) {
            double s = next / (2 * angle);
            V dir = (prev * sin((1 - s) * angle) + u * sin(s * angle)) *
                    (1 / sin(angle));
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
};
// Maximize radial influence along the sphere-clipped blade. Angular distance
// is minimized where the projected segment is perpendicular to the view ray.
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
    if (u.dot(axis) < bound || m.fresh[i] >= m.maxDepth)
      continue;
    double ua = u.dot(a), uv = u.dot(v), den = ua * vv - uv * av;
    double t = den > 1e-14 ? clamp((uv * aa - ua * av) / den, lo, hi)
                           : (u.dot(A) > u.dot(B) ? lo : hi);
    auto value = [&](double x) {
      V q = a + v * x;
      double length = q.len(), cosine = u.dot(q) / length;
      return cosine <= cutoff ? 0.
                              : kernel(2 * acos(std::min(1., cosine)),
                                       2 - length, .45, m.maxDepth);
    };
    // The best joint depth and angle lies between the two individual optima.
    double best = value(t);
    if (best == 0 && u.dot((a + v * t).unit()) <= cutoff)
      continue;
    double l = std::min(t, near), h = std::max(t, near);
    best = std::max(best, value(near));
    for (int j = 0; j < 7 && h - l > 1e-6 && best < m.maxDepth; j++) {
      double x = l + (h - l) / 3, y = h - (h - l) / 3, dx = value(x),
             dy = value(y);
      best = std::max({best, dx, dy});
      if (dx >= dy)
        h = y;
      else
        l = x;
    }
    if (best > m.fresh[i]) {
      m.fresh[i] = best;
      m.dirty = true;
    }
  }
}
