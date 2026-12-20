// Lumilox native AI (C++ -> WebAssembly).
// Real logic used by Lumilox games: A* grid pathfinding for BOTs,
// steering behaviours (seek/flee/wander/separation), finite-state
// helper, and a small utility scorer for BOT decisions.
// Compiled: clang++ --target=wasm32 -O3 -nostdlib -fno-exceptions
//           -fno-rtti -Wl,--no-entry -Wl,--export-all -o wasm/ai.wasm
typedef unsigned int uint32_t;
typedef unsigned char uint8_t;

namespace {

inline float clampf(float x, float lo, float hi) {
  return x < lo ? lo : (x > hi ? hi : x);
}
inline float absf(float x) { return x < 0 ? -x : x; }
inline float sqrtf_(float x) {
  if (x <= 0) return 0;
  float z = x * 0.5f + 0.5f;
  for (int i = 0; i < 16; i++) z = (z + x / z) * 0.5f;
  return z;
}

struct Vec2 {
  float x, z;
  Vec2() : x(0), z(0) {}
  Vec2(float x_, float z_) : x(x_), z(z_) {}
  Vec2 operator+(const Vec2& o) const { return Vec2(x + o.x, z + o.z); }
  Vec2 operator-(const Vec2& o) const { return Vec2(x - o.x, z - o.z); }
  Vec2 operator*(float s) const { return Vec2(x * s, z * s); }
  float length() const { return sqrtf_(x * x + z * z); }
  Vec2 normalized() const {
    float l = length();
    return l > 0.0001f ? Vec2(x / l, z / l) : Vec2();
  }
};

// ---------------- A* pathfinding on a tile grid ----------------
constexpr int GRID_W = 48;
constexpr int GRID_H = 48;
constexpr int GRID_N = GRID_W * GRID_H;

uint8_t g_blocked[GRID_N];
float g_score[GRID_N];
int g_from[GRID_N];
uint8_t g_closed[GRID_N];
int g_path[GRID_N];
int g_path_len = 0;

inline int idx(int x, int y) { return y * GRID_W + x; }
inline bool inside(int x, int y) {
  return x >= 0 && y >= 0 && x < GRID_W && y < GRID_H;
}
inline float heuristic(int x, int y, int tx, int ty) {
  // octile distance
  float dx = absf((float)(x - tx)), dy = absf((float)(y - ty));
  float mn = dx < dy ? dx : dy;
  return (dx + dy) + (1.41421356f - 2.0f) * mn;
}

}  // namespace

extern "C" {

__attribute__((export_name("lx_grid_clear"))) void lx_grid_clear() {
  for (int i = 0; i < GRID_N; i++) g_blocked[i] = 0;
  g_path_len = 0;
}
__attribute__((export_name("lx_grid_block"))) void lx_grid_block(int x, int y, int blocked) {
  if (inside(x, y)) g_blocked[idx(x, y)] = blocked ? 1 : 0;
}
__attribute__((export_name("lx_grid_w"))) int lx_grid_w() { return GRID_W; }
__attribute__((export_name("lx_grid_h"))) int lx_grid_h() { return GRID_H; }

// Returns path length in tiles (0 = no path). Path is start..goal.
__attribute__((export_name("lx_astar"))) int lx_astar(int sx, int sy, int tx, int ty) {
  g_path_len = 0;
  if (!inside(sx, sy) || !inside(tx, ty)) return 0;
  if (g_blocked[idx(tx, ty)]) return 0;
  for (int i = 0; i < GRID_N; i++) {
    g_score[i] = 1e30f;
    g_from[i] = -1;
    g_closed[i] = 0;
  }
  // simple open list as a binary heap of (f, node)
  static int heap[GRID_N];
  static float heap_f[GRID_N];
  int heap_n = 0;
  auto push = [&](int node, float f) {
    int i = heap_n++;
    heap[i] = node;
    heap_f[i] = f;
    while (i > 0) {
      int p = (i - 1) / 2;
      if (heap_f[p] <= heap_f[i]) break;
      int tn = heap[p]; heap[p] = heap[i]; heap[i] = tn;
      float tf = heap_f[p]; heap_f[p] = heap_f[i]; heap_f[i] = tf;
      i = p;
    }
  };
  auto pop = [&]() -> int {
    int top = heap[0];
    heap_n--;
    heap[0] = heap[heap_n];
    heap_f[0] = heap_f[heap_n];
    int i = 0;
    for (;;) {
      int l = i * 2 + 1, r = l + 1, m = i;
      if (l < heap_n && heap_f[l] < heap_f[m]) m = l;
      if (r < heap_n && heap_f[r] < heap_f[m]) m = r;
      if (m == i) break;
      int tn = heap[m]; heap[m] = heap[i]; heap[i] = tn;
      float tf = heap_f[m]; heap_f[m] = heap_f[i]; heap_f[i] = tf;
      i = m;
    }
    return top;
  };
  int start = idx(sx, sy), goal = idx(tx, ty);
  g_score[start] = 0;
  push(start, heuristic(sx, sy, tx, ty));
  const int dirs[8][2] = {{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
  while (heap_n > 0) {
    int cur = pop();
    if (g_closed[cur]) continue;
    g_closed[cur] = 1;
    if (cur == goal) {
      int rev[GRID_N], n = 0;
      for (int c = cur; c >= 0; c = g_from[c]) rev[n++] = c;
      for (int i = 0; i < n; i++) g_path[i] = rev[n - 1 - i];
      g_path_len = n;
      return n;
    }
    int cx = cur % GRID_W, cy = cur / GRID_W;
    for (auto& d : dirs) {
      int nx = cx + d[0], ny = cy + d[1];
      if (!inside(nx, ny)) continue;
      int ni = idx(nx, ny);
      if (g_blocked[ni] || g_closed[ni]) continue;
      // no corner cutting through walls
      if (d[0] && d[1] && (g_blocked[idx(cx + d[0], cy)] ||
                           g_blocked[idx(cx, cy + d[1])]))
        continue;
      float step = (d[0] && d[1]) ? 1.41421356f : 1.0f;
      float tentative = g_score[cur] + step;
      if (tentative < g_score[ni]) {
        g_score[ni] = tentative;
        g_from[ni] = cur;
        push(ni, tentative + heuristic(nx, ny, tx, ty));
      }
    }
  }
  return 0;
}
__attribute__((export_name("lx_path_len"))) int lx_path_len() { return g_path_len; }
__attribute__((export_name("lx_path_x"))) int lx_path_x(int i) {
  return (i >= 0 && i < g_path_len) ? g_path[i] % GRID_W : -1;
}
__attribute__((export_name("lx_path_y"))) int lx_path_y(int i) {
  return (i >= 0 && i < g_path_len) ? g_path[i] / GRID_W : -1;
}

// ---------------- Steering behaviours for BOTs ----------------
namespace {
Vec2 g_pos, g_vel;
float g_wander_angle = 0;
uint32_t g_rng = 0x1234567u;
float frand() {
  g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5;
  return (float)(g_rng >> 8) * (1.0f / 16777216.0f);
}
}  // namespace

__attribute__((export_name("lx_bot_reset"))) void lx_bot_reset(float x, float z) {
  g_pos = Vec2(x, z);
  g_vel = Vec2();
}
__attribute__((export_name("lx_bot_seed"))) void lx_bot_seed(uint32_t s) {
  g_rng = s ? s : 0x1234567u;
}
// mode: 0 seek, 1 flee, 2 wander, 3 arrive (slow near target)
__attribute__((export_name("lx_bot_step"))) float lx_bot_step(
    float dt, float tx, float tz, float max_speed, int mode) {
  Vec2 to = Vec2(tx, tz) - g_pos;
  float dist = to.length();
  Vec2 desired;
  if (mode == 1) {
    desired = to.normalized() * (-max_speed);
  } else if (mode == 2) {
    g_wander_angle += (frand() - 0.5f) * 2.4f * dt * 4.0f;
    // sin/cos via Taylor-free approximation using rotation of velocity
    float c = 1.0f - g_wander_angle * g_wander_angle * 0.5f;
    float s = g_wander_angle;
    Vec2 base = g_vel.length() > 0.1f ? g_vel.normalized() : Vec2(1, 0);
    desired = Vec2(base.x * c - base.z * s, base.x * s + base.z * c) *
              (max_speed * 0.6f);
  } else if (mode == 3) {
    float slow = clampf(dist / 6.0f, 0.0f, 1.0f);
    desired = to.normalized() * (max_speed * slow);
  } else {
    desired = to.normalized() * max_speed;
  }
  Vec2 steer = desired - g_vel;
  float max_force = max_speed * 3.0f;
  if (steer.length() > max_force) steer = steer.normalized() * max_force;
  g_vel = g_vel + steer * dt;
  if (g_vel.length() > max_speed) g_vel = g_vel.normalized() * max_speed;
  g_pos = g_pos + g_vel * dt;
  return dist;
}
__attribute__((export_name("lx_bot_x"))) float lx_bot_x() { return g_pos.x; }
__attribute__((export_name("lx_bot_z"))) float lx_bot_z() { return g_pos.z; }
__attribute__((export_name("lx_bot_vx"))) float lx_bot_vx() { return g_vel.x; }
__attribute__((export_name("lx_bot_vz"))) float lx_bot_vz() { return g_vel.z; }

// Separation push away from a neighbour (call per neighbour, sum in JS
// or use lx_bot_separate which applies it directly).
__attribute__((export_name("lx_bot_separate"))) void lx_bot_separate(
    float nx, float nz, float radius, float strength) {
  Vec2 away = g_pos - Vec2(nx, nz);
  float d = away.length();
  if (d > 0.001f && d < radius) {
    g_vel = g_vel + away.normalized() * (strength * (1.0f - d / radius));
  }
}

// ---------------- Utility scorer for BOT choices ----------------
// Scores an action from weighted considerations, each 0..1.
__attribute__((export_name("lx_utility"))) float lx_utility(
    float health01, float dist01, float reward01, float danger01) {
  float heal = (1.0f - clampf(health01, 0, 1)) * 0.9f;
  float chase = clampf(reward01, 0, 1) * (1.0f - clampf(dist01, 0, 1)) * 1.1f;
  float flee = clampf(danger01, 0, 1) * (1.0f - clampf(health01, 0, 1)) * 1.4f;
  float best = heal;
  int which = 0;
  if (chase > best) { best = chase; which = 1; }
  if (flee > best) { best = flee; which = 2; }
  return (float)which + best * 0.001f;  // 0 heal, 1 chase, 2 flee
}

// ---------------- Finite-state helper ----------------
namespace {
int g_state = 0;
float g_state_time = 0;
}  // namespace
__attribute__((export_name("lx_fsm_set"))) void lx_fsm_set(int state) {
  if (state != g_state) { g_state = state; g_state_time = 0; }
}
__attribute__((export_name("lx_fsm_tick"))) float lx_fsm_tick(float dt) {
  g_state_time += dt;
  return g_state_time;
}
__attribute__((export_name("lx_fsm_state"))) int lx_fsm_state() { return g_state; }

}  // extern "C"
