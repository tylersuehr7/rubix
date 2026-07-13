#include "postfx.h"

namespace rubits {
namespace {

// Bloom tuning.
inline constexpr float kThreshold = 0.34F;  // luminance above which pixels glow
inline constexpr int kBlurDivisor = 2;      // blur targets run at 1/2 resolution

// Shaders are provided in two flavors so the bloom works on both desktop
// (GLSL 330) and mobile/web GLES2 (GLSL 100). The mobile build defines
// RUBITS_GLES; the desktop path is unchanged.
#if defined(RUBITS_GLES)

const char* const kBrightFs = R"(
#version 100
precision mediump float;
varying vec2 fragTexCoord;
uniform sampler2D texture0;
uniform float threshold;
void main() {
    vec3 c = texture2D(texture0, fragTexCoord).rgb;
    float l = dot(c, vec3(0.299, 0.587, 0.114));
    float k = smoothstep(threshold, threshold + 0.18, l);
    gl_FragColor = vec4(c * k, 1.0);
}
)";

const char* const kBlurFs = R"(
#version 100
precision mediump float;
varying vec2 fragTexCoord;
uniform sampler2D texture0;
uniform vec2 direction;
void main() {
    vec2 t = fragTexCoord;
    vec3 sum = texture2D(texture0, t).rgb * 0.2270270270;
    sum += texture2D(texture0, t + direction * 1.3846153846).rgb * 0.3162162162;
    sum += texture2D(texture0, t - direction * 1.3846153846).rgb * 0.3162162162;
    sum += texture2D(texture0, t + direction * 3.2307692308).rgb * 0.0702702703;
    sum += texture2D(texture0, t - direction * 3.2307692308).rgb * 0.0702702703;
    gl_FragColor = vec4(sum, 1.0);
}
)";

#else

// Bright-pass: keep only pixels brighter than the threshold.
const char* const kBrightFs = R"(
#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform float threshold;
out vec4 finalColor;
void main() {
    vec3 c = texture(texture0, fragTexCoord).rgb;
    float l = dot(c, vec3(0.299, 0.587, 0.114));
    float k = smoothstep(threshold, threshold + 0.18, l);
    finalColor = vec4(c * k, 1.0);
}
)";

// Separable 5-tap Gaussian blur along `direction` (one texel step per axis).
const char* const kBlurFs = R"(
#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform vec2 direction;
out vec4 finalColor;
void main() {
    vec2 t = fragTexCoord;
    vec3 sum = texture(texture0, t).rgb * 0.2270270270;
    sum += texture(texture0, t + direction * 1.3846153846).rgb * 0.3162162162;
    sum += texture(texture0, t - direction * 1.3846153846).rgb * 0.3162162162;
    sum += texture(texture0, t + direction * 3.2307692308).rgb * 0.0702702703;
    sum += texture(texture0, t - direction * 3.2307692308).rgb * 0.0702702703;
    finalColor = vec4(sum, 1.0);
}
)";

#endif

void blit_flipped(Texture2D tex, Rectangle dest, Color tint) {
  const Rectangle src = {0.0F, 0.0F, static_cast<float>(tex.width), -static_cast<float>(tex.height)};
  DrawTexturePro(tex, src, dest, {0.0F, 0.0F}, 0.0F, tint);
}

}  // namespace

void PostFx::load() {
  bright_ = LoadShaderFromMemory(nullptr, kBrightFs);
  blur_ = LoadShaderFromMemory(nullptr, kBlurFs);
  threshold_loc_ = GetShaderLocation(bright_, "threshold");
  direction_loc_ = GetShaderLocation(blur_, "direction");
  shaders_ok_ = bright_.id > 0 && blur_.id > 0;
  create_targets(GetRenderWidth(), GetRenderHeight());
  loaded_ = true;
}

void PostFx::create_targets(int rw, int rh) {
  rw_ = rw;
  rh_ = rh;
  scene_ = LoadRenderTexture(rw, rh);
  blur_a_ = LoadRenderTexture(rw / kBlurDivisor, rh / kBlurDivisor);
  blur_b_ = LoadRenderTexture(rw / kBlurDivisor, rh / kBlurDivisor);
  SetTextureFilter(scene_.texture, TEXTURE_FILTER_BILINEAR);
  SetTextureFilter(blur_a_.texture, TEXTURE_FILTER_BILINEAR);
  SetTextureFilter(blur_b_.texture, TEXTURE_FILTER_BILINEAR);
}

void PostFx::destroy_targets() {
  UnloadRenderTexture(scene_);
  UnloadRenderTexture(blur_a_);
  UnloadRenderTexture(blur_b_);
}

void PostFx::unload() {
  if (!loaded_) return;
  destroy_targets();
  UnloadShader(bright_);
  UnloadShader(blur_);
  loaded_ = false;
}

void PostFx::ensure_size() {
  const int rw = GetRenderWidth();
  const int rh = GetRenderHeight();
  if (rw == rw_ && rh == rh_) return;
  destroy_targets();
  create_targets(rw, rh);
}

void PostFx::begin_scene() { BeginTextureMode(scene_); }

void PostFx::end_scene() { EndTextureMode(); }

void PostFx::process() {
  if (!shaders_ok_) return;

  const float threshold = kThreshold;
  SetShaderValue(bright_, threshold_loc_, &threshold, SHADER_UNIFORM_FLOAT);

  const Rectangle half = {0.0F, 0.0F, static_cast<float>(blur_a_.texture.width),
                          static_cast<float>(blur_a_.texture.height)};

  // Bright-pass + downscale: scene -> blur_a.
  BeginTextureMode(blur_a_);
  ClearBackground(BLACK);
  BeginShaderMode(bright_);
  blit_flipped(scene_.texture, half, WHITE);
  EndShaderMode();
  EndTextureMode();

  // Horizontal blur: blur_a -> blur_b.
  Vector2 dir = {1.0F / static_cast<float>(blur_a_.texture.width), 0.0F};
  SetShaderValue(blur_, direction_loc_, &dir, SHADER_UNIFORM_VEC2);
  BeginTextureMode(blur_b_);
  ClearBackground(BLACK);
  BeginShaderMode(blur_);
  blit_flipped(blur_a_.texture, half, WHITE);
  EndShaderMode();
  EndTextureMode();

  // Vertical blur: blur_b -> blur_a.
  dir = {0.0F, 1.0F / static_cast<float>(blur_b_.texture.height)};
  SetShaderValue(blur_, direction_loc_, &dir, SHADER_UNIFORM_VEC2);
  BeginTextureMode(blur_a_);
  ClearBackground(BLACK);
  BeginShaderMode(blur_);
  blit_flipped(blur_b_.texture, half, WHITE);
  EndShaderMode();
  EndTextureMode();
}

void PostFx::draw_to_screen(float intensity) {
  const Rectangle screen = {0.0F, 0.0F, static_cast<float>(GetScreenWidth()),
                            static_cast<float>(GetScreenHeight())};
  blit_flipped(scene_.texture, screen, WHITE);
  if (!shaders_ok_ || intensity <= 0.0F) return;
  BeginBlendMode(BLEND_ADDITIVE);
  blit_flipped(blur_a_.texture, screen, Fade(WHITE, intensity));
  EndBlendMode();
}

}  // namespace rubits
