#pragma once

#include "raylib.h"

namespace rubits {

// Bloom post-processing for the 3D scene. Usage per frame, before BeginDrawing:
//
//   fx.ensure_size();
//   fx.begin_scene(); ...draw 3D...; fx.end_scene();
//   fx.process();
//   BeginDrawing();
//     fx.draw_to_screen(intensity);   // scene + additive glow
//     ...draw HUD...
//   EndDrawing();
//
// Render-texture passes (begin_scene/process) must run outside BeginDrawing,
// per raylib's framebuffer rules. If shaders fail to load it degrades to a
// plain blit (no glow), never a black screen.
class PostFx {
 public:
  void load();
  void unload();

  // Recreates render targets if the framebuffer size changed (e.g. DPI change).
  void ensure_size();

  void begin_scene();
  void end_scene();
  void process();                      // bright-pass + separable blur
  void draw_to_screen(float intensity);

 private:
  void create_targets(int rw, int rh);
  void destroy_targets();

  bool loaded_ = false;
  bool shaders_ok_ = false;
  int rw_ = 0;
  int rh_ = 0;

  RenderTexture2D scene_{};
  RenderTexture2D blur_a_{};
  RenderTexture2D blur_b_{};
  Shader bright_{};
  Shader blur_{};
  int threshold_loc_ = 0;
  int direction_loc_ = 0;
};

}  // namespace rubits
