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

  /// Blit the FBO result to the default framebuffer at the given size.
  void blit_fbo_to_screen(int fb_width, int fb_height);

  void resize(int w, int h);

  Effects& effects() { return m_effects; }

private:
  void create_quad();
  void ensure_fbo(int width, int height);
  Frame read_fbo_pixels_from(GLenum buffer);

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

  Effects m_effects;
  int m_win_width = 1280;
  int m_win_height = 720;
};
