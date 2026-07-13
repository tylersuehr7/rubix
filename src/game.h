#pragma once

#include <memory>

#include "game_mode.h"
#include "interactor.h"
#include "postfx.h"
#include "rubik_cube.h"

namespace rubits {

enum class ModeId { kSandbox, kSpeed, kChaos };

// Top-level application: owns the cube, camera/interactor, post-fx, and active
// mode, and switches between the menu and play screens.
class Game {
 public:
  Game();
  ~Game();

  void update();  // advances one frame of simulation/input
  void render();  // renders the whole frame (owns Begin/EndDrawing)

  // Starts a mode at the currently selected cube size. Used by the menu and by
  // headless capture tooling.
  void start(ModeId id);

 private:
  void update_menu();
  void draw_menu();
  void update_play();
  void render_play();
  void draw_play_hud();
  void to_menu();

  RubikCube cube_;
  Interactor interactor_;
  PostFx postfx_;
  std::unique_ptr<GameMode> mode_;
  enum class Screen { kMenu, kPlaying } screen_ = Screen::kMenu;
  int selected_size_ = 3;

  // Solve celebration: time since the cube became solved (0 while unsolved).
  float celebrate_ = 0.0F;
  bool was_solved_ = false;
};

}  // namespace rubits
