// The pipes of Turtle Rock (rooms 14 and 15). scene.c takes them out of the drawing of the room and puts the ground
// back that they cover. Here they become round tubes, with a wide mouth where Link can climb in.
#include <algorithm>
#include <cmath>
#include "hd2d/terrain.h"

namespace hd2d {

namespace {
const int N = 64, kAround = 16;
constexpr float kCell = 8;
const float kRadius = 7.5f, kHigh = 8.5f, kOver = 24.5f;  // height of the middle; a pipe that crosses others runs above them
const float kMouth = 48, kHalf = 15;                      // length and half the width of a mouth

struct Point { float x, y; int dx, dy; float h; };  // the middle of the pipe, the way it goes on from there, its height
}  // namespace

void Terrain::BuildPipes(const Hd2dRoom &room) {
  auto code = [&](int x, int y) { return x >= 0 && y >= 0 && x < N && y < N ? (int)room.pipe[y * N + x] : 0; };
  const float ox = x0_ + room.x * kCell, oy = y0_ + room.y * kCell;
  Vertex style{};
  style.material = kMatObject, style.ny = 1;
  auto emit = [&](const Vertex &a, const Vertex &b, const Vertex &c, const Vertex &d) {
    const size_t first = verts_.size();
    Quad(a, b, c, d);
    const int row = std::min(std::max((int)((std::min(std::min(a.z, b.z), std::min(c.z, d.z)) - y0_) / kCell), 0), h_ - 1);
    pipes_[row].insert(pipes_[row].end(), verts_.begin() + first, verts_.end());
    verts_.resize(first);
  };
  // The drawings lie in the margin of the map: a mouth of 4 x 6 cells, and beside it a piece of a pipe that goes down.
  auto pipe_ring = [&](const Point &p, float nx, float nz, float along, float v, Vertex *out) {  // along: this much of the way a mitred edge goes on per pixel to the side
    for (int k = 0; k <= kAround; k++) {
      const float a = (2.0f * k / kAround - 1) * 3.14159f, sn = std::sin(a), cs = std::cos(a), side = kRadius * sn;
      Vertex q = style;
      q.x = ox + p.x + side * nx, q.z = oy + p.y + side * nz, q.y = p.h + kRadius * cs;
      q.u = 40 + 6.4f * std::min(std::max(a / 1.9f, -1.0f), 1.0f), q.v = v + side * along;
      q.nx = sn * -p.dy, q.nz = sn * p.dx, q.ny = cs;
      q.u0 = 32, q.v0 = 0, q.u1 = 48, q.v1 = 32;
      out[k] = q;
    }
  };
  std::vector<uint8_t> done(N * N, 0);
  auto trace = [&](float x, float y, int dx, int dy, bool from_mouth) {
    const int dx0 = dx, dy0 = dy;
    std::vector<Point> way(1, Point{ x, y, dx, dy, 0 });  // every eight pixels, and at the corners
    std::vector<int> run(1, 0);                           // the straight run each of them begins
    std::vector<uint8_t> up(1, 0);
    bool to_mouth = false;
    for (int steps = 0; steps < 400; steps++) {
      const int ax = (int)std::floor((x + (dx ? dx * 4 : -4)) / 8), ay = (int)std::floor((y + (dy ? dy * 4 : -4)) / 8);
      const int bx = ax + (dy != 0), by = ay + (dx != 0), a = code(ax, ay), b = code(bx, by);
      if (a == kHd2dPipe_Mouth || b == kHd2dPipe_Mouth) { to_mouth = true; break; }
      if (!a || !b) break;
      done[ay * N + ax] = done[by * N + bx] = 1;
      const int turn = a >= 0xb2 && a <= 0xb5 ? a : b >= 0xb2 && b <= 0xb5 ? b : 0;
      x += dx * 8, y += dy * 8;
      if (turn) {
        // b2: right and down, b3: right and up, b4: left and down, b5: left and up
        const int sx = turn < 0xb4 ? 1 : -1, sy = turn & 1 ? -1 : 1;
        if (dx) dx = 0, dy = sy;
        else dx = sx, dy = 0;
        for (int k = 0; k < 4; k++) done[((int)y / 8 - (k >> 1)) * N + (int)x / 8 - (k & 1)] = 1;
        up.push_back(0);
        way.push_back({ x, y, dx, dy, 0 }), run.push_back((int)up.size() - 1);
        x += dx * 8, y += dy * 8;
      } else if (dy && (code(ax - 1, ay) == 0xb1 || code(ax - 1, ay) == 0xbd) && (code(bx + 1, by) == 0xb1 || code(bx + 1, by) == 0xbd)) up.back() = 1;  // those that go up and down are drawn on top
      way.push_back({ x, y, dx, dy, 0 }), run.push_back((int)up.size() - 1);
    }
    const int n = (int)way.size();
    if (n < 3) return;
    // They are drawn 16 pixels into the rock. They end right behind its wall, which leans away from them, but not in the south.
    auto cut = [&](Point &p, int dx, int dy) { const float d = dy > 0 ? 13 : 7; p.x += dx * d, p.y += dy * d; };  // out of the rock
    if (!from_mouth) cut(way[0], dx0, dy0);
    if (!to_mouth) cut(way[n - 1], -dx, -dy);
    // Heights: straight runs lie level, the high ones rise right behind a corner or a mouth.
    auto ease = [](float t) { t = std::min(std::max(t, 0.0f), 1.0f); return t * t * (3 - 2 * t); };
    for (int i = 0; i < n; i++) {
      int first = i, last = i;
      while (first > 0 && run[first - 1] == run[i]) first--;
      while (last + 1 < n && run[last + 1] == run[i]) last++;
      const int end = std::min(last + 1, n - 1);  // the corner belongs to the next run
      const float from = std::fabs(way[i].x - way[first].x) + std::fabs(way[i].y - way[first].y), to = std::fabs(way[end].x - way[i].x) + std::fabs(way[end].y - way[i].y);
      float rise = 0;  // both ends of a high run are at the height of what follows there
      if (up[run[i]]) {
        rise = 1;
        if (run[i] > 0 || from_mouth) rise = std::min(rise, ease((from - (run[i] > 0 ? 6 : 0)) / 20));
        if (last < n - 1 || to_mouth) rise = std::min(rise, ease((to - (last < n - 1 ? 6 : 0)) / 20));
      }
      way[i].h = kHigh + (kOver - kHigh) * rise;
    }
    for (int i = 0; i + 1 < n; i++) {
      Vertex r[2][kAround + 1];
      const int wx = way[i].dx, wy = way[i].dy;  // of this piece
      const float length = std::fabs(way[i + 1].x - way[i].x) + std::fabs(way[i + 1].y - way[i].y);
      for (int k = 0; k < 2; k++) {
        const Point &p = way[i + k];
        const Point &q = k ? way[i + 1] : way[i > 0 ? i - 1 : 0];  // the direction on the other side of this end
        float nx = -wy, nz = wx, along = 0;
        if (q.dx != wx || q.dy != wy) nx -= q.dy, nz += q.dx, along = nx * wx + nz * wy;
        Point here = p;
        here.dx = wx, here.dy = wy;
        pipe_ring(here, nx, nz, along, 12 + k * length, r[k]);
      }
      for (int k = 0; k < kAround; k++) emit(r[0][k], r[1][k], r[1][k + 1], r[0][k + 1]);
    }
  };

  // A mouth: a wide funnel, cut off at a slant in front, and dark inside.
  auto mouth = [&](float x, float y, int dx, int dy) {  // the middle of its front edge, the way in
    auto shape = [&](float a, float s, float size, float *side, float *up) {
      const float t = std::min(std::max((s - 31) / 16, 0.0f), 1.0f), wide = kHalf + (kRadius - kHalf) * t, high = 13 + (kRadius - 13) * t, mid = 12.5f + (kHigh - 12.5f) * t;
      const float eighth = 0.785398f, d = std::fmod(std::fabs(a) + eighth / 2, eighth) - eighth / 2;
      const float corner = (1 - t) * (0.95f / std::cos(d) + 0.03f) + t;  // eight sides that turn into a circle
      *side = std::sin(a) * wide * corner * size, *up = mid + std::cos(a) * high * corner * size;
    };
    auto at = [&](float a, float s, float size, int look) {  // look: 0 outside, 1 the rim, 2 inside
      float side, up;
      shape(a, std::max(s, 0.0f), size, &side, &up);
      Vertex q = style;
      q.x = ox + x + dx * s - dy * side, q.z = oy + y + dy * s + dx * side, q.y = std::max(up, 0.2f);
      const float half = s < 31 ? 14 : 14 - (s - 31) * 0.47f, b = std::fabs(a), f = (a < 0 ? -1 : 1) * (b < 0.62f ? b / 0.62f * 0.58f : std::min(0.58f + (b - 0.62f) * 0.36f, 1.0f));
      q.u = look == 2 ? 16 : look ? 16 + 5 * f : 16 + half * f, q.v = look == 2 ? 13 : look ? 18.5f : std::min(std::max(s, 19.6f), 46.5f);
      const float in = look == 2 ? -1 : 1;
      q.nx = in * std::sin(a) * -dy, q.nz = in * std::sin(a) * dx, q.ny = in * std::cos(a);
      if (look == 1) q.nx = -dx * 0.6f, q.nz = -dy * 0.6f, q.ny = 0.8f;
      q.u0 = 0, q.v0 = 0, q.u1 = 32, q.v1 = 48;
      return q;
    };
    auto front = [](float a) { return 9.5f + 8.5f * std::cos(a); };
    for (int k = 0; k < kAround; k++) {
      const float a = (2.0f * k / kAround - 1) * 3.14159f, b = (2.0f * (k + 1) / kAround - 1) * 3.14159f;
      const float cuts[5] = { 0, 24, 31, 39, 48 };
      for (int c = 0; c < 4; c++) {
        const float a0 = c ? cuts[c] : front(a), b0 = c ? cuts[c] : front(b);
        emit(at(a, a0, 1, 0), at(a, cuts[c + 1], 1, 0), at(b, cuts[c + 1], 1, 0), at(b, b0, 1, 0));
      }
      emit(at(a, front(a), 1, 1), at(a, front(a) + 0.5f, 0.86f, 1), at(b, front(b) + 0.5f, 0.86f, 1), at(b, front(b), 1, 1));
      emit(at(a, front(a) + 0.5f, 0.86f, 2), at(a, 32, 0.8f, 2), at(b, 32, 0.8f, 2), at(b, front(b) + 0.5f, 0.86f, 2));
      emit(at(a, 32, 0.8f, 2), at(a, 32, 0, 2), at(b, 32, 0, 2), at(b, 32, 0.8f, 2));
    }
  };

  for (int i = 0; i < room.num_mouths; i++) {
    const int x = room.mouths[i] & 63, y = room.mouths[i] >> 6 & 63, way = room.mouths[i] >> 12;  // way: where it opens to, 0 north, 1 south, 2 west, 3 east
    const int dx = way == 2 ? 1 : way == 3 ? -1 : 0, dy = way == 0 ? 1 : way == 1 ? -1 : 0;
    const float fx = (way < 2 ? x + 2 : way == 2 ? x : x + 6) * 8.0f, fy = (way > 1 ? y + 2 : way == 0 ? y : y + 6) * 8.0f;
    mouth(fx, fy, dx, dy);
    const float sx = fx + dx * kMouth, sy = fy + dy * kMouth;
    const int cx = (int)std::floor((sx + (dx ? dx * 4 : -4)) / 8), cy = (int)std::floor((sy + (dy ? dy * 4 : -4)) / 8);
    if (code(cx, cy) && !done[cy * N + cx]) trace(sx, sy, dx, dy, true);
  }
  // Those that run from rock to rock.
  for (int i = 0; i < N * N; i++) {
    const int x = i % N, y = i / N, c = code(x, y);
    if (done[i]) continue;
    if (c == 0xb0 && !code(x - 1, y) && code(x + 1, y) == 0xb0) {
      if (!code(x, y - 1)) trace(x * 8 + 8.0f, y * 8.0f, 0, 1, false);
      else if (!code(x, y + 1)) trace(x * 8 + 8.0f, y * 8 + 8.0f, 0, -1, false);
    } else if (c == 0xb1 && !code(x, y - 1) && code(x, y + 1) == 0xb1) {
      if (!code(x - 1, y)) trace(x * 8.0f, y * 8 + 8.0f, 1, 0, false);
      else if (!code(x + 1, y)) trace(x * 8 + 8.0f, y * 8 + 8.0f, -1, 0, false);
    }
  }
}

}  // namespace hd2d
