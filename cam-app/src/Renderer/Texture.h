#pragma once
#include <GL/glew.h>
#include "Core/Frame.h"

class Texture {
public:
  Texture() = default;
  ~Texture();

  bool create();
  void destroy();
  void upload(const Frame& frame);
  void bind(GLenum unit = GL_TEXTURE0) const;
  void unbind() const;

  GLuint id() const { return m_id; }
  int width() const { return m_width; }
  int height() const { return m_height; }
  bool valid() const { return m_id != 0; }

private:
  GLuint m_id = 0;
  int m_width = 0;
  int m_height = 0;
};
