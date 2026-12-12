// Minimal OpenGL 3.3 core loader: the few entry points this program uses.
#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <GL/gl.h>

#include <string>

typedef char GLchar;

#define GL_FRAGMENT_SHADER 0x8B30
#define GL_VERTEX_SHADER 0x8B31
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_FRAMEBUFFER 0x8D40
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_TEXTURE0 0x84C0
#define GL_RG 0x8227
#define GL_RG32F 0x8230
#define GL_CLAMP_TO_EDGE 0x812F

#define GL_FUNCS(X)                                                                         \
    X(void, glGenVertexArrays, (GLsizei n, GLuint * a))                                     \
    X(void, glBindVertexArray, (GLuint a))                                                  \
    X(GLuint, glCreateShader, (GLenum t))                                                   \
    X(void, glShaderSource, (GLuint s, GLsizei c, const GLchar* const* str, const GLint* len)) \
    X(void, glCompileShader, (GLuint s))                                                    \
    X(void, glGetShaderiv, (GLuint s, GLenum p, GLint * v))                                 \
    X(void, glGetShaderInfoLog, (GLuint s, GLsizei m, GLsizei * l, GLchar * log))           \
    X(GLuint, glCreateProgram, (void))                                                      \
    X(void, glAttachShader, (GLuint p, GLuint s))                                           \
    X(void, glLinkProgram, (GLuint p))                                                      \
    X(void, glGetProgramiv, (GLuint p, GLenum e, GLint * v))                                \
    X(void, glGetProgramInfoLog, (GLuint p, GLsizei m, GLsizei * l, GLchar * log))          \
    X(void, glDeleteShader, (GLuint s))                                                     \
    X(void, glDeleteProgram, (GLuint p))                                                    \
    X(void, glUseProgram, (GLuint p))                                                       \
    X(GLint, glGetUniformLocation, (GLuint p, const GLchar* n))                             \
    X(void, glUniform1i, (GLint l, GLint v))                                                \
    X(void, glUniform1f, (GLint l, GLfloat v))                                              \
    X(void, glUniform2f, (GLint l, GLfloat a, GLfloat b))                                   \
    X(void, glUniform3f, (GLint l, GLfloat a, GLfloat b, GLfloat c))                        \
    X(void, glGenFramebuffers, (GLsizei n, GLuint * f))                                     \
    X(void, glBindFramebuffer, (GLenum t, GLuint f))                                        \
    X(void, glFramebufferTexture2D, (GLenum t, GLenum a, GLenum tt, GLuint tex, GLint lvl)) \
    X(GLenum, glCheckFramebufferStatus, (GLenum t))                                         \
    X(void, glDeleteFramebuffers, (GLsizei n, const GLuint* f))                             \
    X(void, glActiveTexture, (GLenum t))

#define X(ret, name, args)                   \
    typedef ret(APIENTRY* PFN_##name) args; \
    extern PFN_##name name;
GL_FUNCS(X)
#undef X

namespace gl {

// Resolves every function in GL_FUNCS; needs a current context. On failure
// 'missing' names the first function that could not be found.
bool LoadFunctions(std::string& missing);

// Draws one triangle covering the viewport (positions come from gl_VertexID).
void DrawFullscreenTriangle();

}  // namespace gl
