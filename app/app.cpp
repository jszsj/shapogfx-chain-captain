// A lit, turning cube and torus (Graphics3D) under a clock with outlined
// text (Graphics2D). This is the ShapoGFX m5cores3 starter sample adapted
// for the M5Stack Chain Captain: the board has no touch panel; its three
// buttons come in as BUTTON_A (A), BUTTON_B (B) and BUTTON_Y (C). Hold A/B
// to turn the camera, press C to cycle the turning speed (1x, 2.5x, stop).

#include "app.hpp"

#include <cmath>
#include <cstdio>

#include "shapoco/gfx2d/fonts.hpp"
#include "shapoco/gfx3d/gfx3d.hpp"

namespace app {

namespace g2 = shapoco::gfx2d;
namespace g3 = shapoco::gfx3d;

namespace {

// Working memory of the 3D renderer: the triangles of one frame and the
// spans of a scanline. Stats (see update()) tell how much a scene uses.
constexpr size_t ARENA3D_BYTES = 48 * 1024;

int screenW = 0, screenH = 0;
g3::Graphics3D g3d;
bool rendering = false;  // between beginRender() and endRender()
float nextStatsAt = 5.0f;
float fps = 0;
char clockText[16] = "0:00";
float camYaw = 0.0f, camPitch = 0.3f;  // radians, A/B turn the yaw
float spinPhase = 0.0f;                // accumulated so speed changes do not jump
float spinSpeed = 1.0f;                // cycled by C: 1, 2.5, 0
uint16_t prevButtons = 0;

// diffuse color, ambient color, texture, blend mode, reserved...
const g3::Material MAT_CUBE = {
    {0.95f, 0.45f, 0.15f, 1.0f}, {0.95f, 0.45f, 0.15f, 1.0f}, nullptr, g3::BlendMode::NONE, 0, 0, 0, 0,
};
const g3::Material MAT_RING = {
    {0.2f, 0.6f, 0.95f, 1.0f}, {0.2f, 0.6f, 0.95f, 1.0f}, nullptr, g3::BlendMode::NONE, 0, 0, 0, 0,
};

}  // namespace

void setup(int width, int height) {
  screenW = width;
  screenH = height;

  void *arena = platform::alloc(ARENA3D_BYTES, platform::Memory::FAST);
  g3::Config cfg = g3::defaultConfig((int16_t)width, (int16_t)height, arena, ARENA3D_BYTES);
  cfg.renderContexts = DRAW_CORES;  // one per core that calls render()
  if (!arena) {
    std::printf("app: no memory for the 3D renderer\n");
    return;
  }
  g3d.init(cfg);
  g3d.setPerspectiveProjection(50.0f * 3.14159f / 180.0f, (float)width / (float)height, 0.3f, 100.0f);
  g3d.setClearColor({0.04f, 0.05f, 0.10f, 1.0f});
}

void update(const Frame &frame) {
  if (frame.dt > 0) fps += (1.0f / frame.dt - fps) * 0.1f;
  // The time of day once the clock is set, the time since the start until then
  std::tm tm;
  if (platform::localTime(tm)) {
    std::snprintf(clockText, sizeof(clockText), "%d:%02d:%02d", tm.tm_hour, tm.tm_min, tm.tm_sec);
  } else {
    const int s = (int)frame.time;
    std::snprintf(clockText, sizeof(clockText), "+%d:%02d", s / 60, s % 60);
  }

  // The scene of this frame: everything up to the vertex stage happens
  // here, once; draw() only rasterizes.
  const float t = frame.time;
  // How much of the arena the frame just drawn needed: dropped triangles
  // or spans mean holes in the picture, so raise ARENA3D_BYTES (or
  // Config::spanCapacity)
  if (rendering && t >= nextStatsAt) {
    nextStatsAt = t + 5.0f;
    const g3::Stats st = g3d.getStats();
    std::printf("app: %d triangles (%d dropped), arena %u / %u bytes, spans %d / %d (%d dropped)\n",
                st.triCount, st.triDropped, (unsigned)st.arenaUsed, (unsigned)st.arenaSize,
                st.spanPeak, st.spanCapacity, st.spanDropped);
  }
  if (rendering) g3d.endRender();  // of the frame before
  g3d.beginScene();

  // Buttons: A/B turn the camera while held; a new press of C cycles the
  // turning speed (the button bits change on a press edge, not while held)
  const float turn = frame.dt * 1.5f;
  if (frame.buttons & BUTTON_A) camYaw -= turn;
  if (frame.buttons & BUTTON_B) camYaw += turn;
  if ((frame.buttons & BUTTON_Y) && !(prevButtons & BUTTON_Y)) {
    spinSpeed = spinSpeed > 1.5f ? 0.0f : (spinSpeed > 0.5f ? 2.5f : 1.0f);
  }
  prevButtons = frame.buttons;
  spinPhase += frame.dt * spinSpeed;

  const float camDist = 5.3f;
  g3d.lookAt({camDist * std::cos(camPitch) * std::sin(camYaw), camDist * std::sin(camPitch),
              camDist * std::cos(camPitch) * std::cos(camYaw)},
             {0.0f, 0.0f, 0.0f});
  g3d.enableParallelLight({-0.5f, -1.0f, -0.6f}, {1.0f, 1.0f, 1.0f, 1.0f});
  g3d.enableEnvironmentLight({0.25f, 0.25f, 0.35f, 1.0f});

  g3d.pushState();
  g3d.rotate(spinPhase * 0.8f, 0.3f, 1.0f, 0.0f);
  g3d.setMaterial(MAT_CUBE);
  g3d.putCube({0.0f, 0.0f, 0.0f}, {1.4f, 1.4f, 1.4f});
  g3d.popState();

  g3d.pushState();
  g3d.rotate(spinPhase * 0.5f, 1.0f, 0.0f, 0.2f);
  g3d.setMaterial(MAT_RING);
  g3d.putTorus({0.0f, 0.0f, 0.0f}, 1.9f, 0.18f);
  g3d.popState();
  g3d.endScene();

  g3d.beginRender();  // sorts the triangles; render() may follow until endRender()
  rendering = true;
}

void draw(g2::Graphics2D &g, int y, int rows, int core) {
  // 3D first: it fills every pixel of the strip (the clear color where no
  // triangle is). render() takes a screen region and writes it at (0, 0) of
  // the surface, which is the strip.
  g3d.render(core, 0, (int16_t)y, (int16_t)screenW, (int16_t)rows, g.target());

  // 2D on top, in screen coordinates
  // (sizes for the screen: the layout is the application's own work)
  const bool large = screenH >= 400;
  const int margin = large ? 16 : 8;
  g.setTextColor(g2::Colors::WHITE);
  if (large) {
    g.setFont(&g2::ShapoSansP_s27c22a01w04);
    g.setTextOutline(g2::Colors::BLACK, 2);
  } else {
    g.setFont(&g2::ShapoSansP_s21c16a01w03);
    g.setTextOutline(g2::Colors::BLACK, 1);
  }
  g.drawString(margin, margin, clockText);

  g.setFont(&g2::ShapoSansP_s12c09a01w02);
  g.setTextOutline(g2::Colors::BLACK, 1);
  const int lineH = g.textMetrics("A").height;
  const int bottom = screenH - margin - lineH;
  g.drawString(margin, bottom, "ShapoGFX on Chain Captain");
  g.drawString(margin, bottom - lineH - 2, "A/B turn, C spin");

  char buf[24];
  std::snprintf(buf, sizeof(buf), "%d fps", (int)(fps + 0.5f));
  g.drawString(screenW - margin - g.textMetrics(buf).width, bottom, buf);
}

}  // namespace app
