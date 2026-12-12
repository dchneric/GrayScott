#include "gl/Program.h"

static GLuint Compile(GLenum type, const char* src, const char* name, std::string& error) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096] = {};
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        error = std::string("Shader compile failed (") + name + "):\n" + log;
        glDeleteShader(s);
        return 0;
    }
    return s;
}

bool Program::Build(const char* vertexSrc, const char* fragmentSrc, const char* name, std::string& error) {
    GLuint v = Compile(GL_VERTEX_SHADER, vertexSrc, name, error);
    if (!v) return false;
    GLuint f = Compile(GL_FRAGMENT_SHADER, fragmentSrc, name, error);
    if (!f) { glDeleteShader(v); return false; }
    id_ = glCreateProgram();
    glAttachShader(id_, v);
    glAttachShader(id_, f);
    glLinkProgram(id_);
    glDeleteShader(v);
    glDeleteShader(f);
    GLint ok = 0;
    glGetProgramiv(id_, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[4096] = {};
        glGetProgramInfoLog(id_, sizeof(log), nullptr, log);
        error = std::string("Program link failed (") + name + "):\n" + log;
        return false;
    }
    locs_.clear();
    return true;
}

GLint Program::Loc(const char* name) {
    auto it = locs_.find(name);
    if (it != locs_.end()) return it->second;
    GLint l = glGetUniformLocation(id_, name);
    locs_.emplace(name, l);
    return l;
}
