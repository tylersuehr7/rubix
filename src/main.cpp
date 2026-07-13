#include <cstdlib>
#include <string>

#include "game.h"
#include "raylib.h"

namespace {

inline constexpr int kScreenWidth = 1280;
inline constexpr int kScreenHeight = 720;

}  // namespace

int main() {
  SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_HIGHDPI);
  InitWindow(kScreenWidth, kScreenHeight, "Rubix");
  SetTargetFPS(60);

  rubits::Game game;

  // Dev/verification hook: when RUBITS_AUTOSHOT is set, jump straight into a
  // mode, render that many frames, save a framebuffer screenshot, then exit.
  const char* autoshot_env = std::getenv("RUBITS_AUTOSHOT");
  const int autoshot_frames = autoshot_env != nullptr ? std::atoi(autoshot_env) : 0;
  int frame = 0;
  if (autoshot_frames > 0) {
    const char* mode = std::getenv("RUBITS_AUTOMODE");  // menu|sandbox|speed|chaos
    const std::string m = mode != nullptr ? mode : "chaos";
    if (m == "sandbox") game.start(rubits::ModeId::kSandbox);
    else if (m == "speed") game.start(rubits::ModeId::kSpeed);
    else if (m == "chaos") game.start(rubits::ModeId::kChaos);
    // "menu" (or anything else): stay on the menu screen
  }

  while (!WindowShouldClose()) {
    game.update();
    game.render();
    if (IsKeyPressed(KEY_F12)) TakeScreenshot("rubits_shot.png");

    if (autoshot_frames > 0 && ++frame >= autoshot_frames) {
      TakeScreenshot("rubits_shot.png");
      break;
    }
  }

  CloseWindow();
  return 0;
}
