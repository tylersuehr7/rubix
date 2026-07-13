#pragma once

#include <vector>

#include "raylib.h"
#include "rubik_cube.h"

namespace rubits {

// An on-screen action button a mode exposes (drawn and click-handled by Game).
struct HudButton {
  Rectangle rect;
  const char* label;
  int id;
};

// A single game mode: the rules and HUD layered on top of the shared cube and
// camera. Player twisting is handled by the Interactor regardless of mode.
class GameMode {
 public:
  virtual ~GameMode() = default;

  // Called once when the mode becomes active (cube already reset to the chosen
  // size by Game). Use to scramble and initialize timers.
  virtual void enter(RubikCube& cube) = 0;

  // Per-frame mode logic: win checks, timers, injected disruptions.
  virtual void update(RubikCube& cube, float dt) = 0;

  // Draws mode text (timer, move count, status). Buttons are drawn by Game.
  virtual void draw_hud(const RubikCube& cube) const = 0;

  // Action buttons for the current frame, laid out for the given screen size.
  virtual std::vector<HudButton> buttons(int /*screen_w*/, int /*screen_h*/) const { return {}; }

  // Handles a click on one of this mode's buttons.
  virtual void on_button(int /*id*/, RubikCube& /*cube*/) {}

  // Returns and clears any camera shake the mode wants applied this frame.
  virtual float take_shake() { return 0.0F; }

  virtual const char* title() const = 0;
};

}  // namespace rubits
