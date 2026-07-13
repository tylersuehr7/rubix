#pragma once

#include "raylib.h"
#include "rubik_cube.h"

namespace rubits {

// Owns the orbit camera and translates pointer input (mouse or single touch)
// into either a camera orbit or a layer turn on the cube.
//
// Press on a sticker and drag to twist that layer; press on empty space and
// drag to orbit the view. Built on the mouse API, which raylib maps to single
// touch, so the same gestures work on desktop and mobile.
class Interactor {
 public:
  Interactor();

  // Reads pointer/scroll input for this frame and applies it to `cube` and the
  // camera. Call once per frame before RubikCube::update.
  void update(RubikCube& cube);

  // Adds camera shake "trauma" (0..1); decays each frame. Used for juice.
  void add_shake(float amount);

  const Camera3D& camera() const { return camera_; }

 private:
  enum class Drag { kNone, kOrbit, kGrab };

  void recompute_camera();
  void resolve_turn(RubikCube& cube, Vector2 drag);

  Camera3D camera_{};
  float yaw_;
  float pitch_;

  Drag drag_ = Drag::kNone;
  Vec3i grab_cell_{};
  Vector3 grab_normal_{};
  Vector2 press_pos_{};
  bool turn_committed_ = false;
  float trauma_ = 0.0F;
};

}  // namespace rubits
