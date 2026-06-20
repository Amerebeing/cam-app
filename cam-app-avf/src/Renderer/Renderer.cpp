#include "Renderer.h"
#include <iostream>
#include <cstring>
#include <vector>

static const char* kDisplayVS = R"(
#version 410
layout(location = 0) in vec2 a_pos;
layout(location = 1) in vec2 a_uv;
out vec2 v_uv;
void main() {
  gl_Position = vec4(a_pos, 0.0, 1.0);
  v_uv = a_uv;
}
)";

static const char* kDisplayFS = R"(
#version 410
in vec2 v_uv;
uniform sampler2D u_texture;
uniform float u_brightness;
uniform float u_contrast;
uniform float u_saturation;
out vec4 fragColor;
void main() {
  vec4 color = texture(u_texture, v_uv);
  vec3 c = color.rgb + u_brightness;
  c = (c - 0.5) * u_contrast + 0.5;
  float luma = dot(c, vec3(0.299, 0.587, 0.114));
  c = mix(vec3(luma), c, u_saturation);
  fragColor = vec4(c, 1.0);
}
)";

Renderer::Renderer() = default;

Renderer::~Renderer() {
  if (m_vao) glDeleteVertexArrays(1, &m_vao);
  if (m_vbo) glDeleteBuffers(1, &m_vbo);
  if (m_fbo) glDeleteFramebuffers(1, &m_fbo);
  if (m_fbo_tex) glDeleteTextures(1, &m_fbo_tex);
  if (m_pbos[0]) glDeleteBuffers(2, m_pbos);
}

bool Renderer::init() {
  create_quad();

  if (!m_effects.load_all()) {
    std::cerr << "Failed to load shader effects" << std::endl;
    return false;
  }

  if (!m_display_shader.load(kDisplayVS, kDisplayFS)) {
    std::cerr << "Failed to load display shader" << std::endl;
    return false;
  }

  glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
  return true;
}

void Renderer::create_quad() {
  float vertices[] = {
    -1.0f, -1.0f,  0.0f, 0.0f,
     1.0f, -1.0f,  1.0f, 0.0f,
     1.0f,  1.0f,  1.0f, 1.0f,
    -1.0f,  1.0f,  0.0f, 1.0f,
  };

  glGenVertexArrays(1, &m_vao);
  glGenBuffers(1, &m_vbo);
  glBindVertexArray(m_vao);

  glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
  glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
  glEnableVertexAttribArray(1);

  glBindVertexArray(0);
}

void Renderer::ensure_fbo(int width, int height) {
  if (m_fbo && m_fbo_width == width && m_fbo_height == height)
    return;

  if (m_fbo) glDeleteFramebuffers(1, &m_fbo);
  if (m_fbo_tex) glDeleteTextures(1, &m_fbo_tex);
  if (m_pbos[0]) { glDeleteBuffers(2, m_pbos); m_pbos[0] = m_pbos[1] = 0; }

  m_fbo_width = width;
  m_fbo_height = height;

  glGenTextures(1, &m_fbo_tex);
  glBindTexture(GL_TEXTURE_2D, m_fbo_tex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0,
               GL_RGB, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glBindTexture(GL_TEXTURE_2D, 0);

  glGenFramebuffers(1, &m_fbo);
  glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                         GL_TEXTURE_2D, m_fbo_tex, 0);
  GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
  if (status != GL_FRAMEBUFFER_COMPLETE) {
    std::cerr << "FBO incomplete: " << status << std::endl;
  }
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::render_effects_to_fbo(const Texture& texture, float time) {
  if (!texture.valid()) return;

  ensure_fbo(texture.width(), texture.height());

  const auto& shader = m_effects.shader();
  shader.use();
  texture.bind(GL_TEXTURE0);
  m_effects.apply_uniforms(time);

  glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
  glViewport(0, 0, m_fbo_width, m_fbo_height);
  glClear(GL_COLOR_BUFFER_BIT);
  glBindVertexArray(m_vao);
  glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
  glBindVertexArray(0);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);

  shader.unuse();
}

static Frame flip_y(const Frame& src) {
  if (src.empty()) return {};

  Frame result = src;
  int stride = result.width * 3;
  std::vector<uint8_t> row(stride);
  for (int y = 0; y < result.height / 2; y++) {
    int top = y * stride;
    int bot = (result.height - 1 - y) * stride;
    std::memcpy(row.data(), &result.data[top], stride);
    std::memcpy(&result.data[top], &result.data[bot], stride);
    std::memcpy(&result.data[bot], row.data(), stride);
  }
  return result;
}

Frame Renderer::read_fbo_pixels() {
  if (!m_fbo) return {};

  Frame raw;
  raw.width = m_fbo_width;
  raw.height = m_fbo_height;
  raw.channels = 3;
  raw.timestamp = std::chrono::steady_clock::now();
  raw.data.resize(m_fbo_width * m_fbo_height * 3);

  glBindFramebuffer(GL_READ_FRAMEBUFFER, m_fbo);
  glReadPixels(0, 0, m_fbo_width, m_fbo_height,
               GL_RGB, GL_UNSIGNED_BYTE, raw.data.data());
  glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);

  return flip_y(raw);
}

void Renderer::trigger_async_readback() {
  if (!m_fbo) return;

  if (!m_pbos[0])
    glGenBuffers(2, m_pbos);

  int buf_size = m_fbo_width * m_fbo_height * 3;

  glBindBuffer(GL_PIXEL_PACK_BUFFER, m_pbos[m_pbo_write_idx]);
  glBufferData(GL_PIXEL_PACK_BUFFER, buf_size, nullptr, GL_STREAM_READ);

  glBindFramebuffer(GL_READ_FRAMEBUFFER, m_fbo);
  glReadPixels(0, 0, m_fbo_width, m_fbo_height,
               GL_RGB, GL_UNSIGNED_BYTE, nullptr);
  glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
  glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);

  m_pbo_read_idx = m_pbo_write_idx;
  m_pbo_write_idx = (m_pbo_write_idx + 1) % 2;
  m_pbo_pending = true;
}

Frame Renderer::retrieve_async_readback() {
  if (!m_pbo_pending || !m_pbos[0]) return {};

  Frame raw;
  raw.width = m_fbo_width;
  raw.height = m_fbo_height;
  raw.channels = 3;
  raw.timestamp = std::chrono::steady_clock::now();
  raw.data.resize(m_fbo_width * m_fbo_height * 3);

  glBindBuffer(GL_PIXEL_PACK_BUFFER, m_pbos[m_pbo_read_idx]);
  void* ptr = glMapBuffer(GL_PIXEL_PACK_BUFFER, GL_READ_ONLY);
  if (ptr) {
    std::memcpy(raw.data.data(), ptr, raw.data.size());
    glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
  }
  glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);

  m_pbo_pending = false;

  return flip_y(raw);
}

void Renderer::blit_fbo_to_screen(int fb_width, int fb_height) {
  if (!m_fbo_tex) {
    glClear(GL_COLOR_BUFFER_BIT);
    return;
  }

  glViewport(0, 0, fb_width, fb_height);
  glClear(GL_COLOR_BUFFER_BIT);

  m_display_shader.use();
  m_display_shader.set_uniform("u_brightness", m_brightness);
  m_display_shader.set_uniform("u_contrast", m_contrast);
  m_display_shader.set_uniform("u_saturation", m_saturation);

  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, m_fbo_tex);
  m_display_shader.set_uniform("u_texture", 0);

  glBindVertexArray(m_vao);
  glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
  glBindVertexArray(0);

  m_display_shader.unuse();
}

void Renderer::resize(int w, int h) {
  m_win_width = w;
  m_win_height = h;
}
