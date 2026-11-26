#pragma once

#include <glm/glm.hpp>
#include <string>
#include <unordered_map>

namespace dw {

class Shader {
public:
    Shader() = default;
    ~Shader();

    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;
    Shader(Shader&& other) noexcept;
    Shader& operator=(Shader&& other) noexcept;

    bool LoadFromFiles(const std::string& vertexPath, const std::string& fragmentPath);
    bool CompileFromSource(const std::string& vertexSrc, const std::string& fragmentSrc,
                           const std::string& debugName = "inline");

    void Use() const;
    unsigned int Id() const { return programId_; }
    bool IsValid() const { return programId_ != 0; }

    void SetInt(const std::string& name, int v);
    void SetFloat(const std::string& name, float v);
    void SetVec2(const std::string& name, const glm::vec2& v);
    void SetVec3(const std::string& name, const glm::vec3& v);
    void SetVec4(const std::string& name, const glm::vec4& v);
    void SetMat3(const std::string& name, const glm::mat3& m);
    void SetMat4(const std::string& name, const glm::mat4& m);

private:
    int GetUniformLocation(const std::string& name);
    void Destroy();

    unsigned int programId_ = 0;
    std::unordered_map<std::string, int> uniformCache_;
};

} // namespace dw
