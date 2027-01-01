// The two towers on Death Mountain. Both stand at the upper border of the world, where their drawing
// ends in the middle of a storey. They are built of real shapes: every surface the drawing shows gets
// exactly its pixels (row = depth - height), the others are papered with pieces of it.
#include <algorithm>
#include <cmath>
#include "hd2d/terrain.h"

namespace hd2d {

namespace {

constexpr float kCell = 8;

// All places are pixels of the area: x, depth z on the ground, height h above the ground. Only the left
// half is described, the right one is its mirror image.
struct Builder {
  std::vector<Vertex> &out;
  float X, Z, G;    // where pixel 0,0 of the area lies in the world, and the ground
  float U, V;       // and in the texture
  float mid, wide;  // the line it is mirrored at, width of the texture
  bool right = false;
  struct P { float x, z, h, u, v; };

  void Face(const P (&p)[4], float nx, float ny, float nz) {
    Vertex q[4];
    float um = 1e9f, uM = -1e9f, vm = 1e9f, vM = -1e9f;
    for (const P &a : p) um = std::min(um, a.u), uM = std::max(uM, a.u), vm = std::min(vm, a.v), vM = std::max(vM, a.v);
    bool flip = right;  // the half of the drawing that lies outside of the map is replaced by the other one
    if (U + (flip ? 2 * mid - uM : um) < 0 || U + (flip ? 2 * mid - um : uM) > wide) flip = !flip;
    const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
    for (int k = 0; k < 4; k++) {
      const P &a = p[k];
      const float x = right ? 2 * mid - a.x : a.x, u = flip ? 2 * mid - a.u : a.u;
      q[k] = Vertex{ X + x, G + a.h, Z + a.z + G, U + u, V + a.v, (right ? -nx : nx) / len, ny / len, nz / len, kMatObject, 0, 0, 0, 0, 0 };
    }
    const float ua = flip ? 2 * mid - uM : um, ub = flip ? 2 * mid - um : uM;
    for (Vertex &v : q) {
      v.u0 = U + std::floor(ua + 0.01f), v.u1 = std::max(U + std::ceil(ub - 0.01f), v.u0 + 1);
      v.v0 = V + std::floor(vm + 0.01f), v.v1 = std::max(V + std::ceil(vM - 0.01f), v.v0 + 1);
    }
    out.insert(out.end(), { q[0], q[1], q[2], q[0], q[2], q[3] });
  }
  // A piece of floor. What lies beyond the upper border of the world repeats the last 16 rows.
  void Top(float x0, float x1, float z0, float z1, float h, float du = 0, float dv = 0) {
    for (float r = z0 - h + dv, end = z1 - h + dv; r < end - 0.01f;) {
      const float turn = r < 0 ? std::floor(r / 16) * 16 : 0, e = r < 0 ? std::min(end, turn + 16) : end;
      const float a = r + h - dv, b = e + h - dv;
      Face({ { x0, a, h, x0 + du, r - turn }, { x0, b, h, x0 + du, e - turn }, { x1, b, h, x1 + du, e - turn }, { x1, a, h, x1 + du, r - turn } }, 0, 1, 0);
      r = e;
    }
  }
  // Floor made of one piece of the drawing, 16 x 16 or smaller.
  void Tiles(float x0, float x1, float z0, float z1, float h, float u, float v, float w, float d) {
    for (float x = x0; x < x1 - 0.01f; x += w)
      for (float z = z0; z < z1 - 0.01f; z += d) {
        const float a = std::min(w, x1 - x), b = std::min(d, z1 - z);
        Face({ { x, z, h, u, v }, { x, z + b, h, u, v + b }, { x + a, z + b, h, u + a, v + b }, { x + a, z, h, u + a, v } }, 0, 1, 0);
      }
  }
  // An upright face to the front; its foot, at the height 0, would be drawn in row v.
  void Front(float x0, float x1, float z, float h0, float h1, float v, float du = 0) {
    Face({ { x0, z, h1, x0 + du, v - h1 }, { x0, z, h0, x0 + du, v - h0 }, { x1, z, h0, x1 + du, v - h0 }, { x1, z, h1, x1 + du, v - h1 } }, 0, 0, 1);
  }
  // Any upright face in the colour of one pixel.
  void Plain(float xa, float za, float xb, float zb, float h0, float h1, float u, float v) {
    u += 0.5f, v += 0.5f;
    Face({ { xa, za, h1, u, v }, { xa, za, h0, u, v }, { xb, zb, h0, u, v }, { xb, zb, h1, u, v } }, za - zb, 0, xb - xa);
  }
  // Faces to the left, papered with a piece of the drawing that repeats: w pixels from column u.
  void Side(float x, float z0, float z1, float h0, float h1, float u, float w, float v) {
    for (float z = z1; z > z0 + 0.01f; z -= w) {
      const float a = std::min(w, z - z0);
      Face({ { x, z - a, h1, u + w - a, v - h1 }, { x, z - a, h0, u + w - a, v - h0 }, { x, z, h0, u + w, v - h0 }, { x, z, h1, u + w, v - h1 } }, -1, 0, 0);
    }
  }
  // The front half of a round column. Its foot is drawn down to row <foot>; rows above <top> show
  // something else, there its stones repeat.
  // Right of <seen> it is hidden in the drawing by the next one and gets the stones of the big column at
  // 704, whose foot lies in row <big>, below row <big_top>.
  void Column(float x, float foot, float h0, float h1, float top, float down = 0, float seen = 1e9f, float big = 0, float big_top = 0) {
    if (right && x == mid) return;
    const float r = 16, zc = foot + h0 - r;
    const int kSides = 12;
    for (float h = h0; h < h1 - 0.01f; h += 16) {
      const float e = std::min(h + 16, h1);
      for (int k = 0; k < kSides; k++) {
        const float a = (k * 2.0f / kSides - 1) * 1.5707963f, b = ((k + 1) * 2.0f / kSides - 1) * 1.5707963f;
        const float xa = x + r * std::sin(a), xb = x + r * std::sin(b), za = zc + r * std::cos(a), zb = zc + r * std::cos(b);
        const bool other = (xa + xb) / 2 > seen;
        const float dv = other ? big - foot : down, du = other ? 704 - x : 0, limit = other ? big_top : top;
        const float row = foot - r + h0 - e + dv, shift = row < limit ? std::ceil((limit - row) / 16) * 16 : 0;
        const float va = za + dv + shift, vb = zb + dv + shift;
        Face({ { xa, za, e, xa + du, va - e }, { xa, za, h, xa + du, va - h }, { xb, zb, h, xb + du, vb - h }, { xb, zb, e, xb + du, vb - e } }, std::sin((a + b) / 2), 0, std::cos((a + b) / 2));
      }
    }
  }
  // Stairs between two rails. They are drawn from row r0 (above) to r1 and lead from h0 up to h1.
  // x0: left edge of the rail, x1: of the steps. (u, v): a pixel in the colour of the rail's side
  void Stairs(float x0, float x1, float r0, float r1, float h0, float h1, float down, float u, float v) {
    const int n = (int)((r1 - r0) / 4);
    const float up = (h1 - h0) / n, deep = 4 - up;
    for (int k = 0; k < n; k++) {
      const float h = h0 + k * up, z = r1 - k * 4 + h, row = r1 - (k + 1) * 4 + down;
      const float last = std::min(row + 4, r1);
      Face({ { x1, z, h + up, x1, row + deep }, { x1, z, h, x1, last }, { mid, z, h, mid, last }, { mid, z, h + up, mid, row + deep } }, 0, 0, 1);
      Face({ { x1, z - deep, h + up, x1, row }, { x1, z, h + up, x1, row + deep }, { mid, z, h + up, mid, row + deep }, { mid, z - deep, h + up, mid, row } }, 0, 1, 0);
    }
    const float zf = r1 + h0, zb = r0 + h1, rail = 4;
    Face({ { x0, zb, h1 + rail, x0, r0 }, { x0, zf, h0 + rail, x0, r1 - rail }, { x1, zf, h0 + rail, x1, r1 - rail }, { x1, zb, h1 + rail, x1, r0 } }, 0, 1, (h1 - h0) / std::max(zf - zb, 1.0f));
    Front(x0, x1, zf, h0, h0 + rail, r1 + h0);
    for (float x : { x0, x1 })
      Face({ { x, zb, h1 + rail, u + 0.5f, v + 0.5f }, { x, zb, h0, u + 0.5f, v + 0.5f }, { x, zf, h0, u + 0.5f, v + 0.5f }, { x, zf, h0 + rail, u + 0.5f, v + 0.5f } }, x == x0 ? -1 : 1, 0, 0);
  }
};

// Tower of Hera: five storeys, each 32 pixels high and 8 further back than the one below. Under the edge of
// every platform stand eight-sided turrets.
struct Storey { float left; float turrets[2]; };
const Storey kHera[] = { { 640, { 672, 720 } }, { 656, { 696, 0 } }, { 664, { 696, 0 } }, { 672, { 720, 0 } }, { 680, { 712, 0 } } };
constexpr float kHigh = 32, kEdge = 3, kBack = -24;

void BuildHera(Builder &b) {
  const float mid = b.mid, gap0 = 748, gap1 = 752;  // the stairs cut through the lowest platform
  for (int k = 0; k < 5; k++) {
    const Storey &t = kHera[k];
    const float up = 40.0f * k, h0 = kHigh * k, h1 = h0 + kHigh;
    const float foot = 184 - up, zw = foot + h0, wl = t.left + 8;  // the wall
    const float cut = h0 + 24;  // above it the drawing shows the edge of the platform
    // Its corner is cut off, behind it follow the sides with the bricks of the third storey.
    auto wall = [&](float x0, float x1, float low) {
      if (x1 <= x0) return;
      for (float x = x0; x < x1 - 0.01f;) {  // without the turrets
        float e = x1, from = -1;
        for (float c : t.turrets) {
          if (c == 0) continue;
          if (x >= c - 16 && x < c + 16) e = std::min(e, c + 16), from = c + 15;
          else if (c - 16 > x) e = std::min(e, c - 16);
        }
        if (from >= 0) {
          b.Plain(x, zw, e, zw, low, h1, from, foot - 6);
        } else {
          if (low < cut) b.Front(x, e, zw, low, cut, zw);
          b.Plain(x, zw, e, zw, std::max(low, cut), h1, 730, 81);
        }
        x = e;
      }
    };
    if (k == 0) wall(wl + 8, gap0, h0);
    else if (k == 1) wall(wl + 8, gap1, h0), wall(gap1, mid, h0 + 16);
    else wall(wl + 8, mid, h0);
    b.Face({ { wl, zw - 8, h0 + 16, wl, foot - 24 }, { wl, zw - 8, h0, wl, foot - 8 }, { wl + 8, zw, h0, wl + 8, foot }, { wl + 8, zw, h0 + 16, wl + 8, foot - 16 } }, -1, 0, 1);
    b.Plain(wl, zw - 8, wl + 8, zw, h0 + 16, h1, 730, 81);
    b.Side(wl, kBack + 8 * k, zw - 8, h0, cut, 720, 16, 104 + h0);
    b.Plain(wl, kBack + 8 * k, wl, zw - 8, cut, h1, 730, 81);

    // Turrets: a shaft, on it a wider crown.
    for (float c : t.turrets) {
      if (c == 0) continue;
      const float zt = 192 - up + h0, bend = h0 + 17;
      auto prism = [&](float half, float ahead, float low, float high) {
        static const float kIn[] = { 0, 2, 4, 6 }, kUp[] = { 8, 4, 1.5f, 0 };  // its foot is drawn round
        float x[8], z[8];
        for (int s = 0; s < 8; s++) {
          const int n = s < 4 ? s : 7 - s;
          const float in = n == 3 ? half - 8 : kIn[n];
          x[s] = s < 4 ? c - half + in : c + half - in, z[s] = zt - kUp[n] + ahead;
        }
        for (int s = 0; s < 7; s++) {
          const float va = z[s] - ahead, vb = z[s + 1] - ahead;
          b.Face({ { x[s], z[s], high, x[s], va - high }, { x[s], z[s], low, x[s], va - low }, { x[s + 1], z[s + 1], low, x[s + 1], vb - low }, { x[s + 1], z[s + 1], high, x[s + 1], vb - high } }, z[s] - z[s + 1], 0, x[s + 1] - x[s]);
        }
        for (int s = 0; s < 2; s++) {
          const float xs = s ? x[7] : x[0], us = s ? c + half - 2 : c - half + 1;
          b.Face({ { xs, zw, high, us, z[0] - high }, { xs, zw, low, us, z[0] - low }, { xs, z[0], low, us + 1, z[0] - low }, { xs, z[0], high, us + 1, z[0] - high } }, s ? 1.0f : -1.0f, 0, 0);
        }
      };
      prism(14, 0, h0, bend), prism(16, 1.5f, bend, h1 - kEdge);
    }

    // The platform on top of it. Its edge runs around the turrets, one pixel at a time like it is drawn.
    const bool roof = k == 4;  // drawn like that of the third storey
    const float du = roof ? -16 : 0, dv = roof ? 80 : 0;
    auto edge = [&](float x) {
      float e = 156 - up, out = 0;
      for (float c : t.turrets)
        if (c != 0) out = std::max(out, std::min(6.0f, (15 - std::fabs(x + 0.5f - c)) * 0.9f));
      if (x < t.left + 5) e -= t.left + 5 - x;
      return e + std::floor(std::max(out, 0.0f) + 0.5f);
    };
    const float inner = roof ? mid : kHera[k + 1].left + 16, behind = roof ? 0 : 144 - up + h1 - 10;
    for (float x = t.left; x < mid;) {
      const float e = edge(x);
      if (k == 0 && x >= gap0) break;
      float to = x + 1;
      while (to < mid && edge(to) == e && to != inner && !(k == 0 && to == gap0)) to++;
      const float z = e + h1;
      if (roof) {
        const float strip = 156 - up + h1 - 8;
        b.Tiles(x, to, kBack + 32, strip, h1, 648 + std::fmod(x, 8.0f), 96, 8 - std::fmod(x, 8.0f), 16);
        b.Top(x, to, strip, z, h1, du, dv);
      } else {
        b.Top(x, to, x >= inner ? behind : kBack + 8 * k, z, h1);
      }
      const float slope = edge(std::min(x + 2, mid - 1)) - edge(std::max(x - 2, t.left));
      const float nx = to - x > 1.5f ? 0 : -slope / 4;
      b.Face({ { x, z, h1, x + du, e + dv }, { x, z, h1 - kEdge, x + du, e + dv + kEdge }, { to, z, h1 - kEdge, to + du, e + dv + kEdge }, { to, z, h1, to + du, e + dv } }, nx, 0, 1);
      const float next = to < mid ? edge(to) : e;
      if (next != e) b.Face({ { to, e + h1, h1, to + 0.5f + du, e + dv + 0.5f }, { to, e + h1, h1 - kEdge, to + 0.5f + du, e + dv + 0.5f }, { to, next + h1, h1 - kEdge, to + 0.5f + du, e + dv + 0.5f }, { to, next + h1, h1, to + 0.5f + du, e + dv + 0.5f } }, next > e ? -1.0f : 1.0f, 0, 1);
      x = to;
    }
    b.Plain(t.left, kBack + 8 * k, t.left, edge(t.left) + h1, h1 - kEdge, h1, 644, 130);
  }

  // The stairs to the entrance in the second storey, between the two parts of the platform.
  b.Stairs(gap0, gap1, 144, 192, 0, kHigh, 1, 749, 190);
  b.Plain(gap0, 188, gap0, 176, 0, kHigh, 746, 186);
  const float zd = 176, low = kHigh, high = low + 16;
  b.Top(gap1, mid, zd - 16, zd, low);
  b.Plain(gap1, zd - 16, mid, zd - 16, low, high, 760, 132);
  b.Plain(gap1, zd, gap1, zd - 16, low, high, 760, 132);
  b.Face({ { gap1, zd - 16, high, 760.5f, 132.5f }, { gap1, zd, high, 760.5f, 132.5f }, { mid, zd, high, 760.5f, 132.5f }, { mid, zd - 16, high, 760.5f, 132.5f } }, 0, -1, 0);
  const float ahead = 3;
  auto beam = [&](float x0, float x1, float v0, float v1, bool whole) {  // rows v0 to v1 of its front
    const float h1 = low + 144 - v0, h0 = low + 144 - v1;
    b.Front(x0, x1, zd + ahead, h0, h1, low + 144);
    b.Face({ { x0, zd, h1, x0, v0 + 1 }, { x0, zd + ahead, h1, x0, v0 + 2 }, { x1, zd + ahead, h1, x1, v0 + 2 }, { x1, zd, h1, x1, v0 + 1 } }, 0, 1, 0);
    b.Plain(x0, zd, x0, zd + ahead, h0, h1, 747, 124);
    if (!whole) b.Plain(x1, zd + ahead, x1, zd, h0, h1, 747, 124);
  };
  beam(744, mid, 121, 128, true), beam(746, 751, 128, 144, false);
}

// Ganon's Tower. Its platforms have a stepped edge with a row of skulls below it.
struct Step { float x, row; };  // from here on the edge lies in this row
constexpr float kSkulls = 9;    // height of these skulls
constexpr float kPlinth = 9, kTerrace = 67, kBalcony = 107, kUpper = 147, kCrown = 187, kNorth = -40;

void BuildGanon(Builder &b, bool open, bool opens, const std::function<int(int, int)> &colour) {
  const float mid = b.mid;
  auto platform = [&](const Step *steps, int n, float h, float end, float skulls_u, float skulls_v, bool drawn) {
    for (int k = 0; k < n; k++) {
      const float x0 = steps[k].x, x1 = k + 1 < n ? steps[k + 1].x : end, z = steps[k].row + h, z0 = k ? steps[k - 1].row + h : kNorth;
      if (drawn) {
        b.Front(x0, x1, z, h - kSkulls, h, z);
      } else {
        for (float x = x0; x < x1; x += 16) b.Front(x, std::min(x + 16, x1), z, h - kSkulls, h, skulls_v + h, skulls_u - x);
      }
      b.Side(x0, z0, z, h - kSkulls, h, skulls_u, 16, skulls_v + h);
    }
  };
  auto niche = [&](float x0, float x1, float z, float h0, float h1) {  // black
    const float deep = 10, u = 722.5f, v = 130.5f;
    b.Plain(x0, z - deep, x1, z - deep, h0, h1, 722, 130);
    b.Face({ { x0, z - deep, h0, u, v }, { x0, z, h0, u, v }, { x1, z, h0, u, v }, { x1, z - deep, h0, u, v } }, 0, 1, 0);
  };
  // The head of a boar, 32 x 32 pixels from column 720 and row v on, as a relief.
  auto boar = [&](int v, float z, float h0) {
    bool in[32][32];
    const int black = colour(720, v);
    std::vector<int> queue;
    for (auto &line : in) std::fill(line, line + 32, true);
    auto leave = [&](int x, int y) {
      if (x < 0 || y < 0 || x > 31 || y > 31 || !in[y][x] || colour(720 + x, v + y) != black) return;
      in[y][x] = false, queue.push_back(y * 32 + x);
    };
    for (int k = 0; k < 32; k++) leave(k, 0), leave(0, k), leave(31, k), leave(k, 31);
    for (size_t q = 0; q < queue.size(); q++) {
      const int x = queue[q] % 32, y = queue[q] / 32;
      leave(x - 1, y), leave(x + 1, y), leave(x, y - 1), leave(x, y + 1);
    }
    auto deep = [&](float x, float y) {
      const float a = (x - 16) / 17, nx = (x - 16) / 8, ny = (y - 21) / 7;
      return 1 + 7 * std::sqrt(std::max(1 - a * a, 0.0f)) * std::min(1.0f, y / 14) + 3 * std::exp(-nx * nx - ny * ny);
    };
    for (int y = 0; y < 32; y++) {
      for (int x = 0; x < 32; x++) {
        if (!in[y][x]) continue;
        const float u = 720.0f + x, w = (float)(v + y), back = z - 9;
        auto at = [&](int cx, int cy) { return Builder::P{ u + cx, back + deep((float)(x + cx), (float)(y + cy)), h0 + 32 - y - cy, u + cx, w + cy }; };
        const float dx = deep(x + 1.5f, y + 0.5f) - deep(x - 0.5f, y + 0.5f), dy = deep(x + 0.5f, y + 1.5f) - deep(x + 0.5f, y - 0.5f);
        b.Face({ at(0, 0), at(0, 1), at(1, 1), at(1, 0) }, -dx / 2, dy / 2, 1);
        static const int kNext[4][6] = { { -1, 0, 0, 0, 0, 1 }, { 1, 0, 1, 0, 1, 1 }, { 0, -1, 0, 0, 1, 0 }, { 0, 1, 0, 1, 1, 1 } };
        for (const int *e : kNext) {
          const int ox = x + e[0], oy = y + e[1];
          if (ox >= 0 && oy >= 0 && ox < 32 && oy < 32 && in[oy][ox]) continue;
          Builder::P p = at(e[2], e[3]), q = at(e[4], e[5]);
          p.u = q.u = u + 0.5f, p.v = q.v = w + 0.5f;
          Builder::P p2 = p, q2 = q;
          p2.z = q2.z = back - 1;
          b.Face({ p2, p, q, q2 }, (float)e[0], (float)-e[1], 0);
        }
      }
    }
  };

  // The plinth.
  static const Step kLow[] = { { 608, 39 }, { 624, 71 }, { 632, 127 }, { 648, 151 }, { 664, 167 }, { 680, 175 }, { 712, 183 } };
  const float gate = 752;
  platform(kLow, 7, kPlinth, open ? gate : mid, 720, 183, true);
  for (int k = 0; k < 7; k++) {
    const float x1 = k < 6 ? kLow[k + 1].x : mid, z = kLow[k].row + kPlinth;
    if (k < 6) b.Top(kLow[k].x, x1, kNorth, z, kPlinth);
    else b.Top(712, 720, kNorth, z, kPlinth), b.Top(720, open ? gate : mid, 176 + kPlinth, z, kPlinth);
  }
  // Lower storey: round columns, between them two boars and the entrance.
  static const float kLowColumns[][3] = { { 704, 167, 128 }, { 688, 159, 112 }, { 672, 143, 96 }, { 664, 123, 80 }, { 656, 91, 64 } };
  static const float kSeen[] = { 720, 688, 672, 0, 0 };
  for (int k = 0; k < 5; k++) b.Column(kLowColumns[k][0], kLowColumns[k][1], kPlinth, kTerrace - kSkulls, kLowColumns[k][2], 0, kSeen[k], 167, 128);
  for (int k = 1; k < 5; k++) b.Column(656, 91 - 32.0f * k, kPlinth, kTerrace - kSkulls, 64, 32.0f * k, 0, 167, 128);
  niche(720, open ? gate : mid, 176 + kPlinth, kPlinth, kTerrace - kSkulls);
  boar(144, 176 + kPlinth, kPlinth);
  if (open) {
    b.Stairs(gate, 760, 128, 192, 0, 32, 1, 758, 188);
    b.Plain(gate, 192, gate, 144, 0, kTerrace - kSkulls, 722, 130);
    b.Plain(gate, 144, mid, 144, 0, kTerrace - kSkulls, 722, 130);
  } else if (opens) {  // what the game draws there: the halves of the gate, behind them the first stairs
    b.Front(gate, mid, 175 + kPlinth, kPlinth, kTerrace - kSkulls, 175 + kPlinth);
  } else {
    b.Column(mid, 175, kPlinth, kTerrace - kSkulls, 128);
  }

  // The terrace.
  static const Step kMiddle[] = { { 632, 39 }, { 640, 55 }, { 648, 71 }, { 664, 87 }, { 680, 103 }, { 696, 119 } };
  platform(kMiddle, 6, kTerrace, mid, 704, 119, true);
  for (int k = 0; k < 6; k++) {
    const float x1 = k < 5 ? kMiddle[k + 1].x : mid, z = kMiddle[k].row + kTerrace;
    if (k < 5) b.Top(kMiddle[k].x, x1, kNorth, z, kTerrace);
    else b.Top(696, 720, kNorth, z, kTerrace), b.Top(720, mid, 96 + kTerrace, z, kTerrace);
  }
  // Upper storey: higher columns, a small balcony around one of them, and a second way in below a big one.
  const float top = kCrown - kSkulls, small = kTerrace + 48;
  b.Column(704, 95, kTerrace, top, 0);
  b.Column(688, 79, kTerrace, small - 2, 32, 0, 688, 95);
  b.Column(688, 23, small, top, 0, 0, 688, 95);
  b.Column(672, 63, kTerrace, top, 0, 0, 672, 95), b.Column(664, 51, kTerrace, top, 0, 0, 0, 95), b.Column(656, 31, kTerrace, top, 0, 0, 0, 95);
  for (int k = 1; k < 3; k++) b.Column(656, 31 - 32.0f * k, kTerrace, top, 0, 32.0f * k, 0, 95);
  b.Top(672, 690, small + 8, small + 32, small);
  b.Front(672, 690, small + 32, small - 3, small, small + 32 - 1);
  b.Plain(672, small + 8, 672, small + 32, small - 3, small, 676, 28);
  niche(720, mid, 96 + kTerrace, kTerrace, kBalcony - kSkulls);
  boar(64, 96 + kTerrace, kTerrace);
  b.Stairs(752, 760, 80, 104, kTerrace, kTerrace + 12, 0, 753, 90);
  // Two balconies on top of each other, with three columns each.
  static const Step kBig[] = { { 720, 55 } }, kNextOne[] = { { 720, 7 } };
  platform(kBig, 1, kBalcony, mid, 736, 55, true);
  b.Top(720, mid, kBalcony, kBalcony + 55, kBalcony);
  platform(kNextOne, 1, kUpper, mid, 736, 55, false);
  b.Top(720, mid, kUpper - 32, kUpper + 7, kUpper, 0, 48);
  for (float x : { 736.0f, mid }) b.Column(x, 47, kBalcony, kUpper - kSkulls, 8), b.Column(x, -1, kUpper, top, 8, 48);
  // And its top, of which nothing is drawn.
  static const Step kRoof[] = { { 638, -87 }, { 654, -55 }, { 670, -40 }, { 686, -23 }, { 720, -31 } };
  platform(kRoof, 5, kCrown, mid, 704, 119, false);
  for (int k = 0; k < 5; k++) b.Tiles(kRoof[k].x, k < 4 ? kRoof[k + 1].x : mid, kNorth, kRoof[k].row + kCrown, kCrown, 704, 96, 16, 16);
}

struct Place { bool dark; int x0, x1, mid; };  // cells of the overworld, the towers begin in row 0
const Place kPlaces[] = { { false, 3 * 64 + 80, 3 * 64 + 110, 760 }, { true, 3 * 64 + 76, 3 * 64 + 116, 768 } };

// Is this cell of the area part of the tower?
bool Covers(bool dark, int x, int y) {
  if (dark) {
    if (x >= 96) x = 191 - x;
    static const int kFirst[][2] = { { 76, 6 }, { 78, 10 }, { 79, 17 }, { 81, 20 }, { 83, 22 }, { 85, 23 }, { 89, 24 } };
    int rows = 0;
    for (const auto &e : kFirst)
      if (x >= e[0]) rows = e[1];
    return y < rows;
  }
  if (x >= 95) x = 189 - x;
  return x >= 80 && y < 24;
}

}  // namespace

// Called before the ground is known.
void Terrain::FindTowers(const Hd2dScene &s) {
  tower_ = -1;
  const Place &p = kPlaces[s.dark_world != 0];
  for (int i = 0; i < w_ * h_; i++) {
    if (from_[i] < 0 || from_[i] >= 24 * 512) continue;
    const int x = from_[i] % 512, y = from_[i] / 512;
    if (x < p.x0 || x >= p.x1 || !Covers(p.dark, x - 192, y)) continue;
    const bool first = tower_ < 0;
    if (first) tower_ = i, tower_x_ = i % w_ - (x - 192), tower_y_ = i / w_ - y;
    attr_[i] = kHd2dAttr_Prop, props_.push_back({ i, first ? (uint8_t)kTower : (uint8_t)kStonePart });
  }
}

// The ground below the towers is level. Only on the stairs someone walks up.
void Terrain::LevelTowers(const Hd2dScene &s) {
  if (tower_ < 0) return;
  const bool dark = s.dark_world != 0;
  const Place &p = kPlaces[dark];
  auto cell = [&](int x, int y) {
    x += tower_x_, y += tower_y_;
    return x >= 0 && y >= 0 && x < w_ && y < h_ ? I(x, y) : -1;
  };
  const int front = cell(p.x0 - 192 + 12, 25), stair = cell(95, 23);
  if (front < 0) return;
  tower_low_ = ground_[V(front % w_, front / w_)];
  tower_opens_ = dark && s.gate_opens;
  tower_open_ = dark && stair >= 0 && s.attr[stair] == 0x22;  // the last step has appeared
  const int shade = dark ? -1 : cell(80, 21);  // the drawn shadow around it
  auto high = [&](int x, int y) {
    const float row = y * 8.0f;
    if (dark) return tower_open_ && x >= 94 && x <= 98 ? std::min(32.0f, std::max(0.0f, (192 - row) / 2)) : 0.0f;
    return x >= 93 && x <= 97 ? std::min(kHigh, std::max(0.0f, (192 - row) / 1.5f)) : 0.0f;
  };
  for (int y = 0; y < 24; y++) {
    for (int x = p.x0 - 192; x < p.x1 - 192; x++) {
      const int i = cell(x, y);
      if (i < 0 || !Covers(dark, x, y)) continue;
      for (int k = 0; k < 4; k++) ground_[V(i % w_ + (k & 1), i / w_ + (k >> 1))] = tower_low_ + high(x + (k & 1), y + (k >> 1));
      cell_h_[i] = tower_low_ + high(x, y);
      const bool step = dark ? tower_open_ && x >= 94 && x < 98 && y >= 16 : x >= 93 && x < 97 && y >= 16;
      kind_[i] = step ? kStairs : kFlat;
      const bool edge = x == 80 || x == 109, corner = x == 81 || x == 108;
      pyramid_[i] = dark || step || (!edge && y < (corner ? 22 : 23)) ? 3 : edge && y < 20 ? 0 : 4;
      patch_[i] = deck_[i] = bank_[i] = stage_[i] = ladder_[i] = -1;
      rim_[i] = cut_[i] = step_[i] = lip_[i] = 0;
      plains_[i] = std::max(plains_[i], 0);
      plain_[i] = pyramid_[i] == 0 ? shade : -1;
    }
  }
}

void Terrain::EmitTower(bool dark) {
  const float u = tower_x_ * kCell, v = tower_y_ * kCell, wide = w_ * kCell;
  for (int side = 0; side < 2; side++) {
    Builder b{ verts_, x0_ + u, y0_ + v, tower_low_, u, v, (float)kPlaces[dark].mid, wide, side == 1 };
    if (!dark) {
      BuildHera(b);
      continue;
    }
    BuildGanon(b, tower_open_, tower_opens_, [&](int x, int y) {
      const float at = u + x < 0 ? u + 2 * b.mid - 1 - x : u + x;
      return at >= wide ? 0 : (int)paint_[((int)v + y) * w_ * 8 + (int)at];
    });
  }
}

}  // namespace hd2d
