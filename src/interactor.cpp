#include "interactor.h"

#include <cmath>

#include "raymath.h"

namespace rubits {
namespace {

// Orbit camera tuning. Pitch is clamped to keep the cube from flipping.
inline constexpr float kOrbitSpeed = 0.005F;
inline constexpr float kMinPitch = -1.4F;
inline constexpr float kMaxPitch = 1.4F;
inline constexpr float kCameraReach = 14.0F;  // direction length; ortho ignores distance
inline constexpr float kMinZoom = 4.0F;
inline constexpr float kMaxZoom = 18.0F;
inline constexpr float kZoomStep = 0.6F;

// True isometric starting angles: yaw 45 deg, pitch atan(1/sqrt(2)) ~ 35.26 deg.
inline constexpr float kStartYaw = PI / 4.0F;
inline constexpr float kStartPitch = 0.6155F;
inline constexpr float kStartZoom = 9.0F;

// Screen-space drag distance (logical pixels) before a grab commits to a turn.
inline constexpr float kTurnThreshold = 14.0F;

// Camera shake: peak world-space offset and how fast trauma decays.
inline constexpr float kMaxShake = 0.6F;
inline constexpr float kShakeDecay = 1.8F;

float frand() { return static_cast<float>(GetRandomValue(-1000, 1000)) / 1000.0F; }

// Maps an axis-aligned vector to a turn axis and direction (sign of the
// dominant component).
void axis_dir_from_vec(Vector3 v, Axis* axis, int* dir) {
  const float ax = std::fabs(v.x);
  const float ay = std::fabs(v.y);
  const float az = std::fabs(v.z);
  if (ax >= ay && ax >= az) {
    *axis = kAxisX;
    *dir = v.x >= 0.0F ? 1 : -1;
  } else if (ay >= az) {
    *axis = kAxisY;
    *dir = v.y >= 0.0F ? 1 : -1;
  } else {
    *axis = kAxisZ;
    *dir = v.z >= 0.0F ? 1 : -1;
  }
}

int cell_component(Vec3i cell, Axis axis) {
  switch (axis) {
    case kAxisX: return cell.x;
    case kAxisY: return cell.y;
    default: return cell.z;
  }
}

}  // namespace

Interactor::Interactor() : yaw_(kStartYaw), pitch_(kStartPitch) {
  camera_.target = {0.0F, 0.0F, 0.0F};
  camera_.up = {0.0F, 1.0F, 0.0F};
  camera_.fovy = kStartZoom;  // ortho: vertical view height in world units
  camera_.projection = CAMERA_ORTHOGRAPHIC;
  recompute_camera();
}

void Interactor::recompute_camera() {
  const float cp = std::cos(pitch_);
  camera_.position = {std::sin(yaw_) * cp * kCameraReach, std::sin(pitch_) * kCameraReach,
                      std::cos(yaw_) * cp * kCameraReach};
}

// Projects the screen drag onto the grabbed face's two in-plane world axes,
// then turns the layer along the dominant one. The rotation axis is N x T,
// which yields both the axis and the sign of the turn.
void Interactor::resolve_turn(RubikCube& cube, Vector2 drag) {
  const Vector3 center = cube.world_center(grab_cell_);
  const Vector2 origin = GetWorldToScreen(center, camera_);

  const Vector3 axes[3] = {{1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, {0.0F, 0.0F, 1.0F}};
  Vector3 best_tangent{};
  float best_proj = 0.0F;
  for (const Vector3& axis : axes) {
    if (std::fabs(Vector3DotProduct(axis, grab_normal_)) > 0.5F) continue;  // parallel to face
    const Vector2 tip = GetWorldToScreen(Vector3Add(center, Vector3Scale(axis, 0.5F)), camera_);
    Vector2 screen_dir = {tip.x - origin.x, tip.y - origin.y};
    const float len = std::sqrt(screen_dir.x * screen_dir.x + screen_dir.y * screen_dir.y);
    if (len < 1e-4F) continue;
    screen_dir.x /= len;
    screen_dir.y /= len;
    const float proj = drag.x * screen_dir.x + drag.y * screen_dir.y;
    if (std::fabs(proj) > std::fabs(best_proj)) {
      best_proj = proj;
      best_tangent = Vector3Scale(axis, proj >= 0.0F ? 1.0F : -1.0F);
    }
  }
  if (best_proj == 0.0F) return;  // degenerate; wait for a clearer drag

  const Vector3 rot = Vector3CrossProduct(grab_normal_, best_tangent);
  Axis axis;
  int dir;
  axis_dir_from_vec(rot, &axis, &dir);
  cube.enqueue_turn(axis, cell_component(grab_cell_, axis), dir);
  turn_committed_ = true;
}

void Interactor::update(RubikCube& cube) {
  // Zoom (mouse wheel; pinch-to-zoom can map here on mobile later).
  const float wheel = GetMouseWheelMove();
  if (wheel != 0.0F) camera_.fovy = Clamp(camera_.fovy - wheel * kZoomStep, kMinZoom, kMaxZoom);

  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    press_pos_ = GetMousePosition();
    turn_committed_ = false;
    Vec3i cell;
    Vector3 normal;
    const Ray ray = GetScreenToWorldRay(press_pos_, camera_);
    drag_ = cube.raycast(ray, &cell, &normal) ? Drag::kGrab : Drag::kOrbit;
    if (drag_ == Drag::kGrab) {
      grab_cell_ = cell;
      grab_normal_ = normal;
    }
  }

  if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
    if (drag_ == Drag::kOrbit) {
      const Vector2 delta = GetMouseDelta();
      yaw_ -= delta.x * kOrbitSpeed;
      pitch_ = Clamp(pitch_ + delta.y * kOrbitSpeed, kMinPitch, kMaxPitch);
    } else if (drag_ == Drag::kGrab && !turn_committed_) {
      const Vector2 cur = GetMousePosition();
      const Vector2 drag = {cur.x - press_pos_.x, cur.y - press_pos_.y};
      if (std::sqrt(drag.x * drag.x + drag.y * drag.y) >= kTurnThreshold) resolve_turn(cube, drag);
    }
  }

  if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) drag_ = Drag::kNone;

  recompute_camera();

  // Apply decaying camera shake by jittering position and target together.
  if (trauma_ > 0.0F) {
    const float s = trauma_ * trauma_ * kMaxShake;
    const Vector3 jitter = {frand() * s, frand() * s, frand() * s};
    camera_.position = Vector3Add(camera_.position, jitter);
    camera_.target = Vector3Add(camera_.target, jitter);
    trauma_ -= kShakeDecay * GetFrameTime();
    if (trauma_ < 0.0F) trauma_ = 0.0F;
  }
}

void Interactor::add_shake(float amount) {
  trauma_ += amount;
  if (trauma_ > 1.0F) trauma_ = 1.0F;
}

}  // namespace rubits
