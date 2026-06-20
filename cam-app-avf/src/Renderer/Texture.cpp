#include "Texture.h"
#include <cassert>

Texture::~Texture() {
  destroy();
}

bool Texture::create() {
  if (m_id) return true;
  glGenTextures(1, &m_id);
  return m_id != 0;
}

void Texture::destroy() {
  if (m_id) {
    glDeleteTextures(1, &m_id);
    m_id = 0;
    m_width = 0;
    m_height = 0;
  }
}

void Texture::upload(const Frame& frame) {
  if (frame.empty()) return;

  if (!m_id && !create()) return;

  bind();
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

  GLenum format = (frame.channels == 4) ? GL_RGBA : GL_RGB;

  if (frame.width != m_width || frame.height != m_height) {
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, frame.width, frame.height,
                 0, format, GL_UNSIGNED_BYTE, frame.ptr());
    m_width = frame.width;
    m_height = frame.height;
  } else {
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, frame.width, frame.height,
                    format, GL_UNSIGNED_BYTE, frame.ptr());
  }
  unbind();
}

void Texture::bind(GLenum unit) const {
  glActiveTexture(unit);
  glBindTexture(GL_TEXTURE_2D, m_id);
}

void Texture::unbind() const {
  glBindTexture(GL_TEXTURE_2D, 0);
}
