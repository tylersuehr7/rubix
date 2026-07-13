#include "rubik_cube.h"

#include "rlgl.h"

namespace rubits {
namespace {

// World spacing between adjacent cubie centers and the cubie body size. A small
// gap (spacing > body) gives the classic seamed look.
inline constexpr float kSpacing = 1.0F;
inline constexpr float kBodySize = 0.94F;

// Sticker footprint: a thin colored slab laid just proud of a body face.
inline constexpr float kStickerSize = 0.80F;
inline constexpr float kStickerThick = 0.04F;

// Seconds per quarter turn.
inline constexpr float kTurnDuration = 0.16F;

// Smoothstep easing for a turn that starts and ends gently.
float ease(float t) { return t * t * (3.0F - 2.0F * t); }

int cell_component(const Vec3i& cell, Axis axis) {
  switch (axis) {
    case kAxisX: return cell.x;
    case kAxisY: return cell.y;
    default: return cell.z;
  }
}

// Rotates an integer cell 90 degrees about `axis` (right-hand rule for dir>0).
Vec3i rotate_cell(Vec3i c, Axis axis, int dir) {
  if (dir > 0) {
    switch (axis) {
      case kAxisX: return {c.x, -c.z, c.y};
      case kAxisY: return {c.z, c.y, -c.x};
      default: return {-c.y, c.x, c.z};
    }
  }
  switch (axis) {
    case kAxisX: return {c.x, c.z, -c.y};
    case kAxisY: return {-c.z, c.y, c.x};
    default: return {c.y, -c.x, c.z};
  }
}

// The four faces that cycle when rotating about an axis (positive dir order).
// Faces parallel to the axis are unaffected.
const std::array<Face, 4>& face_cycle(Axis axis) {
  static constexpr std::array<Face, 4> kAboutX = {kFacePosY, kFacePosZ, kFaceNegY, kFaceNegZ};
  static constexpr std::array<Face, 4> kAboutY = {kFacePosX, kFaceNegZ, kFaceNegX, kFacePosZ};
  static constexpr std::array<Face, 4> kAboutZ = {kFacePosX, kFacePosY, kFaceNegX, kFaceNegY};
  switch (axis) {
    case kAxisX: return kAboutX;
    case kAxisY: return kAboutY;
    default: return kAboutZ;
  }
}

// Permutes a cubie's sticker faces to match a 90-degree turn about `axis`.
void rotate_stickers(std::array<Color, kFaceCount>& stickers, Axis axis, int dir) {
  const std::array<Face, 4>& cyc = face_cycle(axis);
  std::array<Color, kFaceCount> next = stickers;
  for (int i = 0; i < 4; ++i) {
    const Face from = cyc[i];
    const Face to = dir > 0 ? cyc[(i + 1) % 4] : cyc[(i + 3) % 4];
    next[to] = stickers[from];
  }
  stickers = next;
}

// Expected solved color for an outward face, used by the solved check.
Color solved_color(Face face) {
  switch (face) {
    case kFacePosX: return kStickerRight;
    case kFaceNegX: return kStickerLeft;
    case kFacePosY: return kStickerUp;
    case kFaceNegY: return kStickerDown;
    case kFacePosZ: return kStickerFront;
    default: return kStickerBack;
  }
}

bool same_color(Color a, Color b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }

// Draws one sticker slab centered on the given cubie, facing `face`.
void draw_sticker(Vector3 center, Face face, Color color) {
  constexpr float kOffset = kBodySize * 0.5F;
  Vector3 pos = center;
  Vector3 size{};
  switch (face) {
    case kFacePosX: pos.x += kOffset; size = {kStickerThick, kStickerSize, kStickerSize}; break;
    case kFaceNegX: pos.x -= kOffset; size = {kStickerThick, kStickerSize, kStickerSize}; break;
    case kFacePosY: pos.y += kOffset; size = {kStickerSize, kStickerThick, kStickerSize}; break;
    case kFaceNegY: pos.y -= kOffset; size = {kStickerSize, kStickerThick, kStickerSize}; break;
    case kFacePosZ: pos.z += kOffset; size = {kStickerSize, kStickerSize, kStickerThick}; break;
    case kFaceNegZ: pos.z -= kOffset; size = {kStickerSize, kStickerSize, kStickerThick}; break;
    default: return;
  }
  DrawCubeV(pos, size, color);
}

}  // namespace

RubikCube::RubikCube(int size) : size_(size) { build_solved(); }

void RubikCube::build_solved() {
  cubies_.clear();
  const int half = max_layer();
  const int last = size_ - 1;

  for (int ix = 0; ix < size_; ++ix) {
    for (int iy = 0; iy < size_; ++iy) {
      for (int iz = 0; iz < size_; ++iz) {
        // Skip the fully interior cubies: nothing of them is ever visible.
        const bool on_surface =
            ix == 0 || ix == last || iy == 0 || iy == last || iz == 0 || iz == last;
        if (!on_surface) continue;

        Cubie cubie;
        cubie.cell = {ix - half, iy - half, iz - half};
        cubie.stickers.fill(kStickerNone);

        if (ix == last) cubie.stickers[kFacePosX] = kStickerRight;
        if (ix == 0) cubie.stickers[kFaceNegX] = kStickerLeft;
        if (iy == last) cubie.stickers[kFacePosY] = kStickerUp;
        if (iy == 0) cubie.stickers[kFaceNegY] = kStickerDown;
        if (iz == last) cubie.stickers[kFacePosZ] = kStickerFront;
        if (iz == 0) cubie.stickers[kFaceNegZ] = kStickerBack;

        cubies_.push_back(cubie);
      }
    }
  }
}

void RubikCube::reset(int size) {
  size_ = size;
  queue_.clear();
  animating_ = false;
  anim_progress_ = 0.0F;
  move_count_ = 0;
  build_solved();
}

void RubikCube::enqueue_turn(Axis axis, int layer, int dir) {
  queue_.push_back({axis, layer, dir > 0 ? 1 : -1});
}

void RubikCube::scramble(int count) {
  const int half = max_layer();
  for (int i = 0; i < count; ++i) {
    const Axis axis = static_cast<Axis>(GetRandomValue(0, 2));
    const int layer = GetRandomValue(0, 1) == 0 ? -half : half;  // outer face turns
    const int dir = GetRandomValue(0, 1) == 0 ? -1 : 1;
    enqueue_turn(axis, layer, dir);
  }
}

void RubikCube::begin_next_turn() {
  active_ = queue_.front();
  queue_.pop_front();
  animating_ = true;
  anim_progress_ = 0.0F;
}

void RubikCube::update(float dt) {
  if (!animating_) {
    if (queue_.empty()) return;
    begin_next_turn();
  }

  anim_progress_ += dt / kTurnDuration;
  if (anim_progress_ >= 1.0F) {
    commit_turn(active_);
    animating_ = false;
    anim_progress_ = 0.0F;
    if (!queue_.empty()) begin_next_turn();  // chain turns with no idle frame
  }
}

void RubikCube::commit_turn(const Turn& turn) {
  for (Cubie& cubie : cubies_) {
    if (cell_component(cubie.cell, turn.axis) != turn.layer) continue;
    cubie.cell = rotate_cell(cubie.cell, turn.axis, turn.dir);
    rotate_stickers(cubie.stickers, turn.axis, turn.dir);
  }
  ++move_count_;
}

bool RubikCube::in_active_layer(const Cubie& cubie) const {
  return cell_component(cubie.cell, active_.axis) == active_.layer;
}

bool RubikCube::is_solved() const {
  if (busy()) return false;
  for (const Cubie& cubie : cubies_) {
    for (int f = 0; f < kFaceCount; ++f) {
      if (cubie.stickers[f].a == 0) continue;
      if (!same_color(cubie.stickers[f], solved_color(static_cast<Face>(f)))) return false;
    }
  }
  return true;
}

Vector3 RubikCube::world_center(Vec3i cell) const {
  return {static_cast<float>(cell.x) * kSpacing, static_cast<float>(cell.y) * kSpacing,
          static_cast<float>(cell.z) * kSpacing};
}

bool RubikCube::raycast(Ray ray, Vec3i* out_cell, Vector3* out_normal) const {
  if (busy()) return false;  // don't grab a layer mid-turn
  // Pick box slightly smaller than the spacing so adjacent boxes don't overlap.
  constexpr float kPickHalf = 0.49F;
  bool hit = false;
  float nearest = 0.0F;
  for (const Cubie& cubie : cubies_) {
    const Vector3 c = world_center(cubie.cell);
    const BoundingBox box = {{c.x - kPickHalf, c.y - kPickHalf, c.z - kPickHalf},
                             {c.x + kPickHalf, c.y + kPickHalf, c.z + kPickHalf}};
    const RayCollision rc = GetRayCollisionBox(ray, box);
    if (rc.hit && (!hit || rc.distance < nearest)) {
      hit = true;
      nearest = rc.distance;
      *out_cell = cubie.cell;
      *out_normal = rc.normal;
    }
  }
  return hit;
}

void RubikCube::draw() const {
  // Signed angle (degrees) of the in-flight layer rotation about its axis.
  const float angle = animating_ ? static_cast<float>(active_.dir) * ease(anim_progress_) * 90.0F : 0.0F;
  const Vector3 axis_vec = {active_.axis == kAxisX ? 1.0F : 0.0F, active_.axis == kAxisY ? 1.0F : 0.0F,
                            active_.axis == kAxisZ ? 1.0F : 0.0F};

  for (const Cubie& cubie : cubies_) {
    const Vector3 center = {static_cast<float>(cubie.cell.x) * kSpacing,
                            static_cast<float>(cubie.cell.y) * kSpacing,
                            static_cast<float>(cubie.cell.z) * kSpacing};
    const bool moving = animating_ && in_active_layer(cubie);

    if (moving) {
      rlPushMatrix();
      rlRotatef(angle, axis_vec.x, axis_vec.y, axis_vec.z);  // orbit about cube center
    }

    DrawCubeV(center, {kBodySize, kBodySize, kBodySize}, kPlasticBody);
    for (int f = 0; f < kFaceCount; ++f) {
      const Color color = cubie.stickers[f];
      if (color.a == 0) continue;  // interior face, no sticker
      draw_sticker(center, static_cast<Face>(f), color);
    }

    if (moving) rlPopMatrix();
  }
}

}  // namespace rubits
