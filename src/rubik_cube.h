#pragma once

#include <array>
#include <deque>
#include <vector>

#include "raylib.h"

namespace rubits {

// The six outward faces of a cube, indexed so that opposite faces differ by a
// single bit flip (PosX ^ 1 == NegX, etc.). Order matches sticker storage.
enum Face : int {
  kFacePosX = 0,  // +X  (Right)
  kFaceNegX = 1,  // -X  (Left)
  kFacePosY = 2,  // +Y  (Up)
  kFaceNegY = 3,  // -Y  (Down)
  kFacePosZ = 4,  // +Z  (Front)
  kFaceNegZ = 5,  // -Z  (Back)
  kFaceCount = 6,
};

// Rotation axis for a layer turn.
enum Axis : int { kAxisX = 0, kAxisY = 1, kAxisZ = 2 };

// Western (BOY) color scheme, keyed by outward world face.
inline constexpr Color kStickerRight = {200, 40, 40, 255};    // Red    (+X)
inline constexpr Color kStickerLeft = {235, 120, 25, 255};    // Orange (-X)
inline constexpr Color kStickerUp = {240, 240, 240, 255};     // White  (+Y)
inline constexpr Color kStickerDown = {240, 215, 40, 255};    // Yellow (-Y)
inline constexpr Color kStickerFront = {40, 175, 80, 255};    // Green  (+Z)
inline constexpr Color kStickerBack = {35, 90, 200, 255};     // Blue   (-Z)
inline constexpr Color kPlasticBody = {18, 18, 22, 255};      // Cubie body
inline constexpr Color kStickerNone = {0, 0, 0, 0};           // Interior face

// Integer grid coordinate, centered on the origin (e.g. -1..1 for a 3-cube).
struct Vec3i {
  int x, y, z;
};

// A single layer turn: a 90-degree rotation of `layer` about `axis`. `dir` is
// +1 for a right-hand-rule positive rotation, -1 for negative.
struct Turn {
  Axis axis;
  int layer;
  int dir;
};

// A logical N x N x N twisty cube with animated layer turns. The sticker array
// per cubie doubles as its orientation: a turn permutes both the cubie's cell
// and its stickers, so logic and rendering can never desync.
class RubikCube {
 public:
  explicit RubikCube(int size = 3);

  // Queues a turn. Turns play one at a time; callers may queue many at once.
  void enqueue_turn(Axis axis, int layer, int dir);

  // Queues `count` random face turns to scramble the cube.
  void scramble(int count);

  // Rebuilds a solved cube of the given size, clearing any queued/animating
  // turns and the move counter.
  void reset(int size);

  // Total number of quarter turns committed since the last reset (includes
  // scramble turns).
  int move_count() const { return move_count_; }

  // Advances the active turn animation and starts the next queued turn.
  void update(float dt);

  // True while a turn is animating or queued.
  bool busy() const { return animating_ || !queue_.empty(); }

  // True when every face shows a single color.
  bool is_solved() const;

  // Draws every visible cubie in world space. The caller supplies the active
  // Camera3D via BeginMode3D before calling this.
  void draw() const;

  // World-space center of a grid cell.
  Vector3 world_center(Vec3i cell) const;

  // Casts a ray at the cube. On the nearest hit, fills the hit cubie's cell and
  // the outward face normal, and returns true. Returns false on a miss or while
  // a turn is animating.
  bool raycast(Ray ray, Vec3i* out_cell, Vector3* out_normal) const;

  int size() const { return size_; }
  int max_layer() const { return (size_ - 1) / 2; }

 private:
  // A small cube: its current grid cell and the visible color per outward face.
  struct Cubie {
    Vec3i cell;
    std::array<Color, kFaceCount> stickers;
  };

  void build_solved();
  void begin_next_turn();
  void commit_turn(const Turn& turn);
  bool in_active_layer(const Cubie& cubie) const;

  int size_;
  std::vector<Cubie> cubies_;

  std::deque<Turn> queue_;
  bool animating_ = false;
  Turn active_{};
  float anim_progress_ = 0.0F;  // 0..1 across the active turn
  int move_count_ = 0;
};

}  // namespace rubits
