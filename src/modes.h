#pragma once

#include "game_mode.h"

namespace rubits {

// Button ids shared by the modes (kept distinct so Game can route clicks).
enum HudAction : int {
  kActionScramble = 1,
  kActionReset = 2,
  kActionRestart = 3,
};

// Free play: start solved, scramble or reset at will, no clock or win state.
class SandboxMode : public GameMode {
 public:
  void enter(RubikCube& cube) override;
  void update(RubikCube& cube, float dt) override;
  void draw_hud(const RubikCube& cube) const override;
  std::vector<HudButton> buttons(int screen_w, int screen_h) const override;
  void on_button(int id, RubikCube& cube) override;
  const char* title() const override { return "Sandbox"; }
};

// Shared timing/phase logic for race-the-clock modes: scramble, wait for the
// first player move, time the solve.
class TimedMode : public GameMode {
 public:
  void update(RubikCube& cube, float dt) override;
  std::vector<HudButton> buttons(int screen_w, int screen_h) const override;
  void on_button(int id, RubikCube& cube) override;
  float take_shake() override;

 protected:
  enum class Phase { kScrambling, kReady, kRunning, kDone };

  void start(RubikCube& cube);  // scramble + reset phase/timer

  Phase phase_ = Phase::kScrambling;
  float time_ = 0.0F;
  int baseline_moves_ = 0;
  float pending_shake_ = 0.0F;
};

// Speed mode: scramble, then race to solve. Shows time and player move count.
class SpeedMode : public TimedMode {
 public:
  void enter(RubikCube& cube) override;
  void draw_hud(const RubikCube& cube) const override;
  const char* title() const override { return "Speed"; }
};

// Chaos mode: like Speed, but the cube fights back with periodic random turns
// while the clock runs.
class ChaosMode : public TimedMode {
 public:
  void enter(RubikCube& cube) override;
  void update(RubikCube& cube, float dt) override;
  void draw_hud(const RubikCube& cube) const override;
  const char* title() const override { return "Chaos"; }

 private:
  float chaos_timer_ = 0.0F;
  float flash_ = 0.0F;  // brief warning flash after a disruption
};

}  // namespace rubits
