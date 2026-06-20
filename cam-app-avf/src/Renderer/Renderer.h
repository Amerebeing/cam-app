#pragma once
#include "Texture.h"
#include "Effects.h"
#include "Shader.h"
#include "Core/Frame.h"
#include <GL/glew.h>

class Renderer {
public:
  Renderer();
  ~Renderer();

  bool init();

  /// Render camera texture + current shader effect to offscreen FBO (GPU only).
  void render_effects_to_fbo(const Texture& texture, float time);

  /// Blocking readback for snapshots. Flips Y automatically.
  Frame read_fbo_pixels();

  /// Start async PBO readback (non-blocking). Call every frame while recording.
  void trigger_async_readback();

  /// Retrieve the previously triggered async readback. Returns empty Frame
  /// on first call (no prior frame yet). Flips Y automatically.
  Frame retrieve_async_readback();

  /// Draw the FBO result to the default framebuffer via display shader
  /// (applies brightness/contrast/saturation as final color adjustment).
  void blit_fbo_to_screen(int fb_width, int fb_height);

  // Color adjustment uniforms (applied on every frame)
  void set_brightness(float v) { m_brightness = v; }
  void set_contrast(float v) { m_contrast = v; }
  void set_saturation(float v) { m_saturation = v; }

  float brightness() const { return m_brightness; }
  float contrast() const { return m_contrast; }
  float saturation() const { return m_saturation; }

  void resize(int w, int h);

  Effects& effects() { return m_effects; }

private:
  void create_quad();
  void ensure_fbo(int width, int height);

  GLuint m_vao = 0;
  GLuint m_vbo = 0;
  GLuint m_fbo = 0;
  GLuint m_fbo_tex = 0;
  int m_fbo_width = 0;
  int m_fbo_height = 0;

  // PBO double-buffering for async readback
  GLuint m_pbos[2] = {};
  int m_pbo_write_idx = 0;
  int m_pbo_read_idx = 0;
  bool m_pbo_pending = false;

  // Display shader (applies brightness/contrast/saturation)
  Shader m_display_shader;
  float m_brightness = 0.0f;
  float m_contrast = 1.0f;
  float m_saturation = 1.0f;

  Effects m_effects;
  int m_win_width = 1280;
  int m_win_height = 720;
};
