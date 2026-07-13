#include "game.h"

#include <cmath>

#include "modes.h"
#include "raylib.h"
#include "rlgl.h"

namespace rubits {
namespace {

inline constexpr Color kBackground = {24, 26, 32, 255};
inline constexpr Color kPanel = {38, 41, 50, 255};
inline constexpr Color kPanelHover = {54, 58, 70, 255};
inline constexpr Color kAccent = {40, 175, 80, 255};
inline constexpr Color kTextDim = {150, 155, 165, 255};
inline constexpr float kBloomIntensity = 0.55F;

// Draws a rounded button and returns true if it was clicked this frame.
bool draw_button(Rectangle r, const char* label, int font_size, bool selected) {
  const Vector2 mouse = GetMousePosition();
  const bool hover = CheckCollisionPointRec(mouse, r);
  const Color bg = selected ? kAccent : (hover ? kPanelHover : kPanel);
  DrawRectangleRounded(r, 0.25F, 8, bg);
  const int tw = MeasureText(label, font_size);
  DrawText(label, static_cast<int>(r.x + (r.width - static_cast<float>(tw)) * 0.5F),
           static_cast<int>(r.y + (r.height - static_cast<float>(font_size)) * 0.5F), font_size,
           RAYWHITE);
  return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

// Hit-test only (no drawing), for use in the update phase.
bool clicked(Rectangle r) {
  return CheckCollisionPointRec(GetMousePosition(), r) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

// Damped bounce of the cube scale right after a solve (settles back to 1).
float celebrate_scale(float t) {
  if (t <= 0.0F) return 1.0F;
  return 1.0F + 0.14F * std::exp(-9.0F * t) * std::sin(26.0F * t);
}

// Fading white flash alpha right after a solve.
float celebrate_flash(float t) {
  constexpr float kDuration = 0.45F;
  if (t <= 0.0F || t >= kDuration) return 0.0F;
  return (1.0F - t / kDuration) * 0.45F;
}

// Layout for the menu's mode and size buttons, centered on the screen.
Rectangle mode_rect(int screen_w, int slot) {
  constexpr float kW = 220.0F;
  constexpr float kH = 56.0F;
  constexpr float kGap = 16.0F;
  const float x = static_cast<float>(screen_w) * 0.5F - kW * 0.5F;
  const float y = 250.0F + static_cast<float>(slot) * (kH + kGap);
  return {x, y, kW, kH};
}

Rectangle size_rect(int screen_w, int slot) {
  constexpr float kW = 64.0F;
  constexpr float kH = 56.0F;
  constexpr float kGap = 14.0F;
  const float total = kW * 3.0F + kGap * 2.0F;
  const float x = static_cast<float>(screen_w) * 0.5F - total * 0.5F + static_cast<float>(slot) * (kW + kGap);
  return {x, 180.0F, kW, kH};
}

const Rectangle kBackButton = {20.0F, 20.0F, 110.0F, 40.0F};

}  // namespace

Game::Game() {
  cube_.reset(selected_size_);
  postfx_.load();
}

Game::~Game() { postfx_.unload(); }

void Game::start(ModeId id) {
  cube_.reset(selected_size_);
  switch (id) {
    case ModeId::kSandbox: mode_ = std::make_unique<SandboxMode>(); break;
    case ModeId::kSpeed: mode_ = std::make_unique<SpeedMode>(); break;
    case ModeId::kChaos: mode_ = std::make_unique<ChaosMode>(); break;
  }
  mode_->enter(cube_);
  celebrate_ = 0.0F;
  was_solved_ = false;
  screen_ = Screen::kPlaying;
}

void Game::to_menu() {
  mode_.reset();
  screen_ = Screen::kMenu;
}

void Game::update() {
  if (screen_ == Screen::kMenu) {
    update_menu();
  } else {
    update_play();
  }
  cube_.update(GetFrameTime());
}

void Game::update_menu() {
  const int w = GetScreenWidth();
  const int sizes[3] = {3, 5, 7};
  for (int i = 0; i < 3; ++i) {
    if (clicked(size_rect(w, i))) selected_size_ = sizes[i];
  }
  if (clicked(mode_rect(w, 0))) start(ModeId::kSandbox);
  if (clicked(mode_rect(w, 1))) start(ModeId::kSpeed);
  if (clicked(mode_rect(w, 2))) start(ModeId::kChaos);
}

void Game::update_play() {
  if (IsKeyPressed(KEY_ESCAPE)) {
    to_menu();
    return;
  }

  // Process HUD buttons first so a click on one doesn't also drag the cube.
  bool ui_consumed = false;
  const Vector2 mouse = GetMousePosition();
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    if (CheckCollisionPointRec(mouse, kBackButton)) {
      to_menu();
      return;
    }
    for (const HudButton& b : mode_->buttons(GetScreenWidth(), GetScreenHeight())) {
      if (CheckCollisionPointRec(mouse, b.rect)) {
        mode_->on_button(b.id, cube_);
        ui_consumed = true;
        break;
      }
    }
  }

  if (!ui_consumed) interactor_.update(cube_);

  const float dt = GetFrameTime();
  mode_->update(cube_, dt);
  interactor_.add_shake(mode_->take_shake());

  // Track the solve celebration timer (resets whenever the cube is unsolved).
  const bool solved = cube_.is_solved();
  if (solved && !was_solved_) interactor_.add_shake(0.7F);
  celebrate_ = solved ? celebrate_ + dt : 0.0F;
  was_solved_ = solved;
}

void Game::render() {
  if (screen_ == Screen::kMenu) {
    BeginDrawing();
    ClearBackground(kBackground);
    draw_menu();
    EndDrawing();
  } else {
    render_play();
  }
}

void Game::draw_menu() {
  const int w = GetScreenWidth();
  DrawText("RUBIX", w / 2 - MeasureText("RUBIX", 64) / 2, 70, 64, RAYWHITE);
  DrawText("Cube size", w / 2 - MeasureText("Cube size", 18) / 2, 152, 18, kTextDim);

  const int sizes[3] = {3, 5, 7};
  for (int i = 0; i < 3; ++i) {
    draw_button(size_rect(w, i), TextFormat("%d", sizes[i]), 24, selected_size_ == sizes[i]);
  }
  draw_button(mode_rect(w, 0), "Sandbox", 24, false);
  draw_button(mode_rect(w, 1), "Speed", 24, false);
  draw_button(mode_rect(w, 2), "Chaos", 24, false);
}

void Game::render_play() {
  // Render the 3D cube into the post-fx scene target (outside BeginDrawing).
  postfx_.ensure_size();
  postfx_.begin_scene();
  ClearBackground(kBackground);
  BeginMode3D(interactor_.camera());
  const float scale = celebrate_scale(celebrate_);
  rlPushMatrix();
  rlScalef(scale, scale, scale);
  cube_.draw();
  rlPopMatrix();
  EndMode3D();
  postfx_.end_scene();
  postfx_.process();

  BeginDrawing();
  ClearBackground(kBackground);
  postfx_.draw_to_screen(kBloomIntensity);
  const float flash = celebrate_flash(celebrate_);
  if (flash > 0.0F) DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(RAYWHITE, flash));
  draw_play_hud();
  EndDrawing();
}

void Game::draw_play_hud() {
  DrawText(mode_->title(), 20, 76, 28, RAYWHITE);
  mode_->draw_hud(cube_);

  draw_button(kBackButton, "< Menu", 18, false);
  for (const HudButton& b : mode_->buttons(GetScreenWidth(), GetScreenHeight())) {
    draw_button(b.rect, b.label, 20, false);
  }
  DrawFPS(GetScreenWidth() - 90, 20);
}

}  // namespace rubits
