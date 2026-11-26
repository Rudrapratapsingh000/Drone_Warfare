#include "renderer/Shader.hpp"
#include "core/Logger.hpp"

#include <GL/glew.h>
#include <glm/gtc/type_ptr.hpp>
#include <fstream>
#include <sstream>

namespace dw {

namespace {
bool ReadTextFile(const std::string& path, std::string& out) {
    std::ifstream f(path);
    if (!f.is_open()) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

unsigned int CompileStage(GLenum type, const std::string& src, const std::string& name) {
    const unsigned int id = glCreateShader(type);
    const char* ptr = src.c_str();
    glShaderSource(id, 1, &ptr, nullptr);
    glCompileShader(id);

    GLint ok = 0;
    glGetShaderiv(id, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        GLint len = 0;
        glGetShaderiv(id, GL_INFO_LOG_LENGTH, &len);
        std::string log(static_cast<size_t>(std::max(len, 1)), '\0');
        glGetShaderInfoLog(id, len, nullptr, log.data());
        DW_LOG_ERROR("Shader", "Compile error in " + name + ":\n" + log);
        glDeleteShader(id);
        return 0;
    }
    return id;
}
} // namespace

Shader::~Shader() {
    Destroy();
}

Shader::Shader(Shader&& other) noexcept
    : programId_(other.programId_), uniformCache_(std::move(other.uniformCache_)) {
    other.programId_ = 0;
}

Shader& Shader::operator=(Shader&& other) noexcept {
    if (this != &other) {
        Destroy();
        programId_ = other.programId_;
        uniformCache_ = std::move(other.uniformCache_);
        other.programId_ = 0;
    }
    return *this;
}

void Shader::Destroy() {
    if (programId_ != 0) {
        glDeleteProgram(programId_);
        programId_ = 0;
    }
    uniformCache_.clear();
}

bool Shader::LoadFromFiles(const std::string& vertexPath, const std::string& fragmentPath) {
    std::string vSrc, fSrc;
    if (!ReadTextFile(vertexPath, vSrc)) {
        DW_LOG_ERROR("Shader", "Cannot open vertex shader: " + vertexPath);
        return false;
    }
    if (!ReadTextFile(fragmentPath, fSrc)) {
        DW_LOG_ERROR("Shader", "Cannot open fragment shader: " + fragmentPath);
        return false;
    }
    return CompileFromSource(vSrc, fSrc, vertexPath + " + " + fragmentPath);
}

bool Shader::CompileFromSource(const std::string& vertexSrc, const std::string& fragmentSrc,
                               const std::string& debugName) {
    Destroy();

    const unsigned int vs = CompileStage(GL_VERTEX_SHADER, vertexSrc, debugName + " [VS]");
    if (vs == 0) return false;
    const unsigned int fs = CompileStage(GL_FRAGMENT_SHADER, fragmentSrc, debugName + " [FS]");
    if (fs == 0) {
        glDeleteShader(vs);
        return false;
    }

    const unsigned int prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        GLint len = 0;
        glGetProgramiv(prog, GL_INFO_LOG_LENGTH, &len);
        std::string log(static_cast<size_t>(std::max(len, 1)), '\0');
        glGetProgramInfoLog(prog, len, nullptr, log.data());
        DW_LOG_ERROR("Shader", "Link error in " + debugName + ":\n" + log);
        glDeleteProgram(prog);
        return false;
    }

    programId_ = prog;
    return true;
}

void Shader::Use() const {
    glUseProgram(programId_);
}

int Shader::GetUniformLocation(const std::string& name) {
    auto it = uniformCache_.find(name);
    if (it != uniformCache_.end()) return it->second;
    const int loc = glGetUniformLocation(programId_, name.c_str());
    uniformCache_[name] = loc;
    return loc;
}

void Shader::SetInt(const std::string& name, int v) {
    const int loc = GetUniformLocation(name);
    if (loc >= 0) glUniform1i(loc, v);
}

void Shader::SetFloat(const std::string& name, float v) {
    const int loc = GetUniformLocation(name);
    if (loc >= 0) glUniform1f(loc, v);
}

void Shader::SetVec2(const std::string& name, const glm::vec2& v) {
    const int loc = GetUniformLocation(name);
    if (loc >= 0) glUniform2fv(loc, 1, glm::value_ptr(v));
}

void Shader::SetVec3(const std::string& name, const glm::vec3& v) {
    const int loc = GetUniformLocation(name);
    if (loc >= 0) glUniform3fv(loc, 1, glm::value_ptr(v));
}

void Shader::SetVec4(const std::string& name, const glm::vec4& v) {
    const int loc = GetUniformLocation(name);
    if (loc >= 0) glUniform4fv(loc, 1, glm::value_ptr(v));
}

void Shader::SetMat3(const std::string& name, const glm::mat3& m) {
    const int loc = GetUniformLocation(name);
    if (loc >= 0) glUniformMatrix3fv(loc, 1, GL_FALSE, glm::value_ptr(m));
}

void Shader::SetMat4(const std::string& name, const glm::mat4& m) {
    const int loc = GetUniformLocation(name);
    if (loc >= 0) glUniformMatrix4fv(loc, 1, GL_FALSE, glm::value_ptr(m));
}

} // namespace dw
