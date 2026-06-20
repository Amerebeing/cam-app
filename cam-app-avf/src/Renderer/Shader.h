#pragma once
#include <GL/glew.h>
#include <string>
#include <unordered_map>

class Shader {
public:
  Shader() = default;
  ~Shader();

  Shader(Shader&& other) noexcept
    : m_program(other.m_program), m_uniform_cache(std::move(other.m_uniform_cache)) {
    other.m_program = 0;
  }

  Shader& operator=(Shader&& other) noexcept {
    if (this != &other) {
      if (m_program) glDeleteProgram(m_program);
      m_program = other.m_program;
      m_uniform_cache = std::move(other.m_uniform_cache);
      other.m_program = 0;
    }
    return *this;
  }

  Shader(const Shader&) = delete;
  Shader& operator=(const Shader&) = delete;

  bool load(const std::string& vertex_src, const std::string& fragment_src);
  void use() const;
  void unuse() const;

  void set_uniform(const std::string& name, int val) const;
  void set_uniform(const std::string& name, float val) const;
  void set_uniform(const std::string& name, float v0, float v1) const;
  void set_uniform(const std::string& name, float v0, float v1, float v2) const;
  void set_uniform(const std::string& name, float v0, float v1, float v2, float v3) const;

  GLuint id() const { return m_program; }
  bool valid() const { return m_program != 0; }

private:
  GLuint compile(GLenum type, const std::string& src);
  GLint uniform_location(const std::string& name) const;

  GLuint m_program = 0;
  mutable std::unordered_map<std::string, GLint> m_uniform_cache;
};
