#include "Renderer.h"

#include <Graphics/Graphics.h>
#include <glad/gl.h>
#include <glm/gtc/type_ptr.hpp>

#include <cstddef>
#include <limits>
#include <utility>

namespace Artnae
{
    namespace
    {
        constexpr char VertexShaderSource[] = R"glsl(#version 330 core
layout (location = 0) in vec3 a_Position;
layout (location = 1) in vec4 a_Color;
uniform mat4 u_Model;
uniform mat4 u_View;
uniform mat4 u_Projection;
out vec4 v_Color;
void main() { v_Color = a_Color; gl_Position = u_Projection * u_View * u_Model * vec4(a_Position, 1.0); }
)glsl";
        constexpr char FragmentShaderSource[] = R"glsl(#version 330 core
in vec4 v_Color;
out vec4 FragColor;
void main() { FragColor = v_Color; }
)glsl";

        GLuint CompileShader(GLenum type, const char* source, std::string* error)
        {
            const GLuint shader = glCreateShader(type);
            glShaderSource(shader, 1, &source, nullptr);
            glCompileShader(shader);
            GLint compiled = GL_FALSE;
            glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
            if (compiled == GL_TRUE)
                return shader;
            GLint logLength = 0;
            glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLength);
            std::string log(static_cast<std::size_t>(logLength > 1 ? logLength : 1), '\0');
            glGetShaderInfoLog(shader, logLength, nullptr, log.data());
            if (error)
                *error = "OpenGL shader compilation failed: " + log;
            glDeleteShader(shader);
            return 0;
        }

        GLuint CreateProgram(std::string* error)
        {
            const GLuint vertexShader = CompileShader(GL_VERTEX_SHADER, VertexShaderSource, error);
            if (!vertexShader)
                return 0;
            const GLuint fragmentShader = CompileShader(GL_FRAGMENT_SHADER, FragmentShaderSource, error);
            if (!fragmentShader)
            {
                glDeleteShader(vertexShader);
                return 0;
            }
            const GLuint program = glCreateProgram();
            glAttachShader(program, vertexShader);
            glAttachShader(program, fragmentShader);
            glLinkProgram(program);
            glDeleteShader(vertexShader);
            glDeleteShader(fragmentShader);
            GLint linked = GL_FALSE;
            glGetProgramiv(program, GL_LINK_STATUS, &linked);
            if (linked == GL_TRUE)
                return program;
            GLint logLength = 0;
            glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLength);
            std::string log(static_cast<std::size_t>(logLength > 1 ? logLength : 1), '\0');
            glGetProgramInfoLog(program, logLength, nullptr, log.data());
            if (error)
                *error = "OpenGL shader linking failed: " + log;
            glDeleteProgram(program);
            return 0;
        }
    }

    struct Renderer::Impl
    {
        GraphicsDevice Device;
        GLuint Program = 0;
        GLuint VertexArray = 0;
        GLuint VertexBuffer = 0;
        GLuint IndexBuffer = 0;
        GLint ModelLocation = -1;
        GLint ViewLocation = -1;
        GLint ProjectionLocation = -1;
    };

    Renderer::Renderer() = default;
    Renderer::~Renderer() { Destroy(); }

    bool Renderer::Create(Window& window, std::string* error)
    {
        if (error)
            error->clear();
        if (IsReady())
        {
            if (error)
                *error = "Renderer is already initialized.";
            return false;
        }
        auto implementation = std::make_unique<Impl>();
        if (!implementation->Device.Create(window, error))
            return false;
        implementation->Program = CreateProgram(error);
        if (!implementation->Program)
        {
            implementation->Device.Destroy();
            return false;
        }

        glGenVertexArrays(1, &implementation->VertexArray);
        glGenBuffers(1, &implementation->VertexBuffer);
        glGenBuffers(1, &implementation->IndexBuffer);
        if (!implementation->VertexArray || !implementation->VertexBuffer || !implementation->IndexBuffer)
        {
            if (error)
                *error = "Failed to create OpenGL mesh buffers.";
            glDeleteBuffers(1, &implementation->IndexBuffer);
            glDeleteBuffers(1, &implementation->VertexBuffer);
            glDeleteVertexArrays(1, &implementation->VertexArray);
            glDeleteProgram(implementation->Program);
            implementation->Device.Destroy();
            return false;
        }
        implementation->ModelLocation = glGetUniformLocation(implementation->Program, "u_Model");
        implementation->ViewLocation = glGetUniformLocation(implementation->Program, "u_View");
        implementation->ProjectionLocation = glGetUniformLocation(implementation->Program, "u_Projection");

        glBindVertexArray(implementation->VertexArray);
        glBindBuffer(GL_ARRAY_BUFFER, implementation->VertexBuffer);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, implementation->IndexBuffer);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(RenderVertex),
            reinterpret_cast<const void*>(offsetof(RenderVertex, Position)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(RenderVertex),
            reinterpret_cast<const void*>(offsetof(RenderVertex, Color)));
        glBindVertexArray(0);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);
        m_Impl = std::move(implementation);
        return true;
    }

    void Renderer::Destroy() noexcept
    {
        if (!m_Impl)
            return;
        if (m_Impl->Device.IsReady())
        {
            glDeleteBuffers(1, &m_Impl->IndexBuffer);
            glDeleteBuffers(1, &m_Impl->VertexBuffer);
            glDeleteVertexArrays(1, &m_Impl->VertexArray);
            glDeleteProgram(m_Impl->Program);
        }
        m_Impl->Device.Destroy();
        m_Impl.reset();
    }

    bool Renderer::IsReady() const noexcept
    {
        return m_Impl && m_Impl->Device.IsReady() && m_Impl->Program != 0;
    }

    bool Renderer::GetOutputSize(int& width, int& height) const noexcept
    {
        return IsReady() && m_Impl->Device.GetDrawableSize(width, height);
    }

    bool Renderer::BeginFrame(RenderColor clearColor) noexcept
    {
        if (!IsReady())
            return false;
        int width = 0;
        int height = 0;
        if (!m_Impl->Device.GetDrawableSize(width, height))
            return false;
        glViewport(0, 0, width, height);
        glClearColor(clearColor.R, clearColor.G, clearColor.B, clearColor.A);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        return glGetError() == GL_NO_ERROR;
    }

    bool Renderer::DrawIndexedTriangles(
        std::span<const RenderVertex> vertices,
        std::span<const std::uint32_t> indices,
        const Math::Matrix4& model,
        const Math::Matrix4& view,
        const Math::Matrix4& projection) noexcept
    {
        if (!IsReady() || vertices.empty() || indices.empty() || indices.size() % 3 != 0 ||
            vertices.size() > static_cast<std::size_t>(std::numeric_limits<GLsizei>::max()) ||
            indices.size() > static_cast<std::size_t>(std::numeric_limits<GLsizei>::max()) ||
            vertices.size_bytes() > static_cast<std::size_t>(std::numeric_limits<GLsizeiptr>::max()) ||
            indices.size_bytes() > static_cast<std::size_t>(std::numeric_limits<GLsizeiptr>::max()))
            return false;
        for (const auto index : indices)
        {
            if (index >= vertices.size())
                return false;
        }

        glUseProgram(m_Impl->Program);
        glUniformMatrix4fv(m_Impl->ModelLocation, 1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix4fv(m_Impl->ViewLocation, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(m_Impl->ProjectionLocation, 1, GL_FALSE, glm::value_ptr(projection));
        glBindVertexArray(m_Impl->VertexArray);
        glBindBuffer(GL_ARRAY_BUFFER, m_Impl->VertexBuffer);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size_bytes()), vertices.data(), GL_STREAM_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_Impl->IndexBuffer);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(indices.size_bytes()), indices.data(), GL_STREAM_DRAW);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indices.size()), GL_UNSIGNED_INT, nullptr);
        glBindVertexArray(0);
        return glGetError() == GL_NO_ERROR;
    }

    bool Renderer::EndFrame() noexcept
    {
        return IsReady() && m_Impl->Device.Present();
    }
}
