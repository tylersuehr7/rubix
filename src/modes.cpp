#include "modes.h"

#include <cstdio>

namespace rubits {
namespace {

inline constexpr int kScrambleTurns = 25;
inline constexpr float kChaosInterval = 3.5F;  // seconds between disruptions
inline constexpr int kHudLeft = 20;

// Bottom-edge action button laid out from the right.
HudButton bottom_button(int screen_w, int screen_h, int slot, const char* label, int id) {
  constexpr float kW = 150.0F;
  constexpr float kH = 44.0F;
  constexpr float kPad = 16.0F;
  const float x = static_cast<float>(screen_w) - (kW + kPad) * static_cast<float>(slot + 1);
  const float y = static_cast<float>(screen_h) - kH - kPad;
  return {{x, y, kW, kH}, label, id};
}

// Formats seconds as M:SS.cs into a static buffer for HUD text.
const char* format_time(float seconds) {
  static char buf[32];
  const int total_cs = static_cast<int>(seconds * 100.0F);
  std::snprintf(buf, sizeof(buf), "%d:%02d.%02d", total_cs / 6000, (total_cs / 100) % 60,
                total_cs % 100);
  return buf;
}

}  // namespace

// --- Sandbox -----------------------------------------------------------------

void SandboxMode::enter(RubikCube& /*cube*/) {}

void SandboxMode::update(RubikCube& /*cube*/, float /*dt*/) {}

void SandboxMode::draw_hud(const RubikCube& cube) const {
  DrawText(TextFormat("Moves: %d", cube.move_count()), kHudLeft, 110, 20, RAYWHITE);
  if (cube.is_solved()) DrawText("SOLVED", kHudLeft, 138, 24, GREEN);
}

std::vector<HudButton> SandboxMode::buttons(int screen_w, int screen_h) const {
  return {bottom_button(screen_w, screen_h, 0, "Scramble", kActionScramble),
          bottom_button(screen_w, screen_h, 1, "Reset", kActionReset)};
}

void SandboxMode::on_button(int id, RubikCube& cube) {
  if (id == kActionScramble) cube.scramble(kScrambleTurns);
  if (id == kActionReset) cube.reset(cube.size());
}

// --- Timed (shared) ----------------------------------------------------------

void TimedMode::start(RubikCube& cube) {
  cube.scramble(kScrambleTurns);
  phase_ = Phase::kScrambling;
  time_ = 0.0F;
  baseline_moves_ = 0;
}

void TimedMode::update(RubikCube& cube, float dt) {
  switch (phase_) {
    case Phase::kScrambling:
      if (!cube.busy()) {
        baseline_moves_ = cube.move_count();
        phase_ = Phase::kReady;
      }
      break;
    case Phase::kReady:
      if (cube.move_count() > baseline_moves_) {
        phase_ = Phase::kRunning;
        time_ = 0.0F;
      }
      break;
    case Phase::kRunning:
      time_ += dt;
      if (cube.is_solved()) {
        phase_ = Phase::kDone;
        pending_shake_ += 0.7F;  // solve punch
      }
      break;
    case Phase::kDone:
      break;
  }
}

float TimedMode::take_shake() {
  const float s = pending_shake_;
  pending_shake_ = 0.0F;
  return s;
}

std::vector<HudButton> TimedMode::buttons(int screen_w, int screen_h) const {
  return {bottom_button(screen_w, screen_h, 0, "Restart", kActionRestart)};
}

void TimedMode::on_button(int id, RubikCube& cube) {
  if (id == kActionRestart) {
    cube.reset(cube.size());
    enter(cube);
  }
}

// --- Speed -------------------------------------------------------------------

void SpeedMode::enter(RubikCube& cube) { start(cube); }

void SpeedMode::draw_hud(const RubikCube& cube) const {
  const int player_moves = cube.move_count() - baseline_moves_;
  switch (phase_) {
    case Phase::kScrambling:
      DrawText("Scrambling...", kHudLeft, 110, 22, GRAY);
      break;
    case Phase::kReady:
      DrawText("Twist any face to start the clock", kHudLeft, 110, 22, YELLOW);
      break;
    case Phase::kRunning:
      DrawText(format_time(time_), kHudLeft, 108, 40, RAYWHITE);
      DrawText(TextFormat("Moves: %d", player_moves), kHudLeft, 152, 20, GRAY);
      break;
    case Phase::kDone:
      DrawText(format_time(time_), kHudLeft, 108, 40, GREEN);
      DrawText(TextFormat("Solved in %d moves!", player_moves), kHudLeft, 152, 22, GREEN);
      break;
  }
}

// --- Chaos -------------------------------------------------------------------

void ChaosMode::enter(RubikCube& cube) {
  start(cube);
  chaos_timer_ = 0.0F;
  flash_ = 0.0F;
}

void ChaosMode::update(RubikCube& cube, float dt) {
  TimedMode::update(cube, dt);
  if (flash_ > 0.0F) flash_ -= dt;
  if (phase_ != Phase::kRunning) return;

  chaos_timer_ += dt;
  if (chaos_timer_ >= kChaosInterval && !cube.busy()) {
    const Axis axis = static_cast<Axis>(GetRandomValue(0, 2));
    const int outer = cube.max_layer();
    cube.enqueue_turn(axis, GetRandomValue(0, 1) == 0 ? -outer : outer,
                      GetRandomValue(0, 1) == 0 ? -1 : 1);
    chaos_timer_ = 0.0F;
    flash_ = 0.6F;
    pending_shake_ += 0.4F;  // jolt on each disruption
  }
}

void ChaosMode::draw_hud(const RubikCube& cube) const {
  switch (phase_) {
    case Phase::kScrambling:
      DrawText("Scrambling...", kHudLeft, 110, 22, GRAY);
      break;
    case Phase::kReady:
      DrawText("Twist any face to start - then survive the chaos", kHudLeft, 110, 22, YELLOW);
      break;
    case Phase::kRunning:
      DrawText(format_time(time_), kHudLeft, 108, 40, RAYWHITE);
      if (flash_ > 0.0F) DrawText("CHAOS!", kHudLeft, 152, 24, RED);
      break;
    case Phase::kDone:
      DrawText(format_time(time_), kHudLeft, 108, 40, GREEN);
      DrawText("Order from chaos!", kHudLeft, 152, 22, GREEN);
      break;
  }
  (void)cube;
}

}  // namespace rubits
