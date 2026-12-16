#include "GraphicsDevice.h"

#include <SDL3/SDL.h>
#include <glad/gl.h>
#include <glm/gtc/type_ptr.hpp>

#include <cstddef>
#include <atomic>
#include <limits>
#include <string>
#include <unordered_map>
#include <utility>

namespace Artnae
{
    namespace
    {
        std::uint64_t NextResourceId() noexcept
        {
            static std::atomic<std::uint64_t> next{1};
            auto id = next.fetch_add(1, std::memory_order_relaxed);
            if (id == 0)
                id = next.fetch_add(1, std::memory_order_relaxed);
            return id;
        }

        void ClearGraphicsErrors() noexcept
        {
            while (glGetError() != GL_NO_ERROR)
            {
            }
        }

        struct MeshObjects
        {
            GLuint VertexArray = 0;
            GLuint VertexBuffer = 0;
            GLuint IndexBuffer = 0;
            GLsizei IndexCount = 0;
        };

        struct ShaderObjects
        {
            GLuint Program = 0;
            GLint ModelLocation = -1;
            GLint ViewLocation = -1;
            GLint ProjectionLocation = -1;
            GLint TintLocation = -1;
            GLint TextureLocation = -1;
            GLint HasTextureLocation = -1;
        };

        GLuint CompileShader(GLenum type, const std::string& source, std::string* error)
        {
            const GLuint shader = glCreateShader(type);
            if (!shader)
            {
                if (error)
                    *error = "OpenGL could not allocate a shader object.";
                return 0;
            }
            const char* sourcePointer = source.c_str();
            glShaderSource(shader, 1, &sourcePointer, nullptr);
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

        bool BuildShaderProgram(
            std::string_view vertexSource,
            std::string_view fragmentSource,
            ShaderObjects& result,
            std::string* error)
        {
            const GLuint vertexShader = CompileShader(GL_VERTEX_SHADER, std::string(vertexSource), error);
            if (!vertexShader)
                return false;
            const GLuint fragmentShader = CompileShader(GL_FRAGMENT_SHADER, std::string(fragmentSource), error);
            if (!fragmentShader)
            {
                glDeleteShader(vertexShader);
                return false;
            }

            result.Program = glCreateProgram();
            if (!result.Program)
            {
                glDeleteShader(vertexShader);
                glDeleteShader(fragmentShader);
                if (error)
                    *error = "OpenGL could not allocate a shader program.";
                return false;
            }
            glAttachShader(result.Program, vertexShader);
            glAttachShader(result.Program, fragmentShader);
            glLinkProgram(result.Program);
            glDeleteShader(vertexShader);
            glDeleteShader(fragmentShader);

            GLint linked = GL_FALSE;
            glGetProgramiv(result.Program, GL_LINK_STATUS, &linked);
            if (linked != GL_TRUE)
            {
                GLint logLength = 0;
                glGetProgramiv(result.Program, GL_INFO_LOG_LENGTH, &logLength);
                std::string log(static_cast<std::size_t>(logLength > 1 ? logLength : 1), '\0');
                glGetProgramInfoLog(result.Program, logLength, nullptr, log.data());
                if (error)
                    *error = "OpenGL shader linking failed: " + log;
                glDeleteProgram(result.Program);
                result.Program = 0;
                return false;
            }

            result.ModelLocation = glGetUniformLocation(result.Program, "u_Model");
            result.ViewLocation = glGetUniformLocation(result.Program, "u_View");
            result.ProjectionLocation = glGetUniformLocation(result.Program, "u_Projection");
            result.TintLocation = glGetUniformLocation(result.Program, "u_Tint");
            result.TextureLocation = glGetUniformLocation(result.Program, "u_Texture");
            result.HasTextureLocation = glGetUniformLocation(result.Program, "u_HasTexture");
            return true;
        }
    }

    struct GraphicsDevice::Impl
    {
        SDL_Window* NativeWindow = nullptr;
        SDL_GLContext Context = nullptr;
        std::unordered_map<std::uint64_t, MeshObjects> Meshes;
        std::unordered_map<std::uint64_t, ShaderObjects> Shaders;
        std::unordered_map<std::uint64_t, GLuint> Textures;

        [[nodiscard]] bool MakeCurrent() const noexcept
        {
            return NativeWindow && Context && SDL_GL_MakeCurrent(NativeWindow, Context);
        }
    };

    GraphicsDevice::GraphicsDevice() = default;
    GraphicsDevice::~GraphicsDevice() { Destroy(); }

    bool GraphicsDevice::Create(Window& window, std::string* error)
    {
        if (error)
            error->clear();
        if (IsReady())
        {
            if (error)
                *error = "Graphics device is already initialized.";
            return false;
        }
        auto* nativeWindow = static_cast<SDL_Window*>(window.GetNativeHandle());
        if (!nativeWindow)
        {
            if (error)
                *error = "Cannot create a graphics device for a closed window.";
            return false;
        }

        auto implementation = std::make_unique<Impl>();
        implementation->NativeWindow = nativeWindow;
        implementation->Context = SDL_GL_CreateContext(nativeWindow);
        if (!implementation->Context)
        {
            if (error)
                *error = SDL_GetError();
            return false;
        }
        if (!SDL_GL_MakeCurrent(nativeWindow, implementation->Context))
        {
            if (error)
                *error = SDL_GetError();
            SDL_GL_DestroyContext(implementation->Context);
            return false;
        }
        int majorVersion = 0;
        int minorVersion = 0;
        int profile = 0;
        if (!SDL_GL_GetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, &majorVersion) ||
            !SDL_GL_GetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, &minorVersion) ||
            !SDL_GL_GetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, &profile) ||
            majorVersion < 3 || (majorVersion == 3 && minorVersion < 3) ||
            (profile & SDL_GL_CONTEXT_PROFILE_CORE) == 0)
        {
            if (error)
                *error = "The driver did not create an OpenGL 3.3 core context.";
            SDL_GL_MakeCurrent(nullptr, nullptr);
            SDL_GL_DestroyContext(implementation->Context);
            return false;
        }
        if (!gladLoadGL(reinterpret_cast<GLADloadfunc>(SDL_GL_GetProcAddress)))
        {
            if (error)
                *error = "Failed to load OpenGL 3.3 core functions.";
            SDL_GL_MakeCurrent(nullptr, nullptr);
            SDL_GL_DestroyContext(implementation->Context);
            return false;
        }

        SDL_GL_SetSwapInterval(1);
        m_Impl = std::move(implementation);
        ClearGraphicsErrors();
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);
        return true;
    }

    void GraphicsDevice::Destroy() noexcept
    {
        if (!m_Impl)
            return;
        if (m_Impl->Context)
        {
            if (m_Impl->MakeCurrent())
            {
                for (const auto& [id, mesh] : m_Impl->Meshes)
                {
                    (void)id;
                    glDeleteBuffers(1, &mesh.IndexBuffer);
                    glDeleteBuffers(1, &mesh.VertexBuffer);
                    glDeleteVertexArrays(1, &mesh.VertexArray);
                }
                for (const auto& [id, shader] : m_Impl->Shaders)
                {
                    (void)id;
                    glDeleteProgram(shader.Program);
                }
                for (const auto& [id, texture] : m_Impl->Textures)
                {
                    (void)id;
                    glDeleteTextures(1, &texture);
                }
            }
            SDL_GL_MakeCurrent(nullptr, nullptr);
            SDL_GL_DestroyContext(m_Impl->Context);
        }
        m_Impl.reset();
    }

    bool GraphicsDevice::IsReady() const noexcept
    {
        return m_Impl && m_Impl->NativeWindow && m_Impl->Context;
    }

    bool GraphicsDevice::GetDrawableSize(int& width, int& height) const noexcept
    {
        return IsReady() && SDL_GetWindowSizeInPixels(m_Impl->NativeWindow, &width, &height);
    }

    bool GraphicsDevice::BeginFrame(GraphicsColor clearColor) noexcept
    {
        if (!IsReady() || !m_Impl->MakeCurrent())
            return false;
        int width = 0;
        int height = 0;
        if (!GetDrawableSize(width, height))
            return false;
        ClearGraphicsErrors();
        glViewport(0, 0, width, height);
        glClearColor(clearColor.R, clearColor.G, clearColor.B, clearColor.A);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        return glGetError() == GL_NO_ERROR;
    }

    bool GraphicsDevice::Present() noexcept
    {
        if (!IsReady() || !m_Impl->MakeCurrent())
            return false;
        SDL_GL_SwapWindow(m_Impl->NativeWindow);
        return true;
    }

    bool GraphicsDevice::CreateMesh(
        std::span<const GraphicsVertex> vertices,
        std::span<const std::uint32_t> indices,
        MeshHandle& mesh,
        std::string* error)
    {
        mesh = {};
        if (error)
            error->clear();
        if (!IsReady() || !m_Impl->MakeCurrent() || vertices.empty() || indices.empty() || indices.size() % 3 != 0 ||
            indices.size() > static_cast<std::size_t>(std::numeric_limits<GLsizei>::max()) ||
            vertices.size_bytes() > static_cast<std::size_t>(std::numeric_limits<GLsizeiptr>::max()) ||
            indices.size_bytes() > static_cast<std::size_t>(std::numeric_limits<GLsizeiptr>::max()))
        {
            if (error)
                *error = "Mesh data is empty, invalid, or exceeds OpenGL limits.";
            return false;
        }
        for (const auto index : indices)
        {
            if (index >= vertices.size())
            {
                if (error)
                    *error = "Mesh index is outside the vertex array.";
                return false;
            }
        }

        ClearGraphicsErrors();
        MeshObjects objects;
        objects.IndexCount = static_cast<GLsizei>(indices.size());
        glGenVertexArrays(1, &objects.VertexArray);
        glGenBuffers(1, &objects.VertexBuffer);
        glGenBuffers(1, &objects.IndexBuffer);
        if (!objects.VertexArray || !objects.VertexBuffer || !objects.IndexBuffer)
        {
            glDeleteBuffers(1, &objects.IndexBuffer);
            glDeleteBuffers(1, &objects.VertexBuffer);
            glDeleteVertexArrays(1, &objects.VertexArray);
            if (error)
                *error = "OpenGL failed to allocate mesh buffers.";
            return false;
        }

        glBindVertexArray(objects.VertexArray);
        glBindBuffer(GL_ARRAY_BUFFER, objects.VertexBuffer);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size_bytes()), vertices.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, objects.IndexBuffer);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(indices.size_bytes()), indices.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(GraphicsVertex),
            reinterpret_cast<const void*>(offsetof(GraphicsVertex, Position)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(GraphicsVertex),
            reinterpret_cast<const void*>(offsetof(GraphicsVertex, Color)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(GraphicsVertex),
            reinterpret_cast<const void*>(offsetof(GraphicsVertex, TexCoord)));
        glBindVertexArray(0);
        if (glGetError() != GL_NO_ERROR)
        {
            glDeleteBuffers(1, &objects.IndexBuffer);
            glDeleteBuffers(1, &objects.VertexBuffer);
            glDeleteVertexArrays(1, &objects.VertexArray);
            if (error)
                *error = "OpenGL failed while uploading mesh data.";
            return false;
        }

        const auto id = NextResourceId();
        try
        {
            m_Impl->Meshes.emplace(id, objects);
        }
        catch (...)
        {
            glDeleteBuffers(1, &objects.IndexBuffer);
            glDeleteBuffers(1, &objects.VertexBuffer);
            glDeleteVertexArrays(1, &objects.VertexArray);
            throw;
        }
        mesh.Value = id;
        return true;
    }

    void GraphicsDevice::DestroyMesh(MeshHandle mesh) noexcept
    {
        if (!IsReady() || !mesh || !m_Impl->MakeCurrent())
            return;
        const auto iterator = m_Impl->Meshes.find(mesh.Value);
        if (iterator == m_Impl->Meshes.end())
            return;
        const auto& objects = iterator->second;
        glDeleteBuffers(1, &objects.IndexBuffer);
        glDeleteBuffers(1, &objects.VertexBuffer);
        glDeleteVertexArrays(1, &objects.VertexArray);
        m_Impl->Meshes.erase(iterator);
    }

    bool GraphicsDevice::HasMesh(MeshHandle mesh) const noexcept
    {
        return IsReady() && mesh && m_Impl->Meshes.contains(mesh.Value);
    }

    bool GraphicsDevice::CreateShader(
        std::string_view vertexSource,
        std::string_view fragmentSource,
        ShaderHandle& shader,
        std::string* error)
    {
        shader = {};
        if (error)
            error->clear();
        if (!IsReady() || !m_Impl->MakeCurrent())
        {
            if (error)
                *error = "Graphics device is not initialized.";
            return false;
        }

        ClearGraphicsErrors();
        ShaderObjects objects;
        if (!BuildShaderProgram(vertexSource, fragmentSource, objects, error))
            return false;
        const auto id = NextResourceId();
        try
        {
            m_Impl->Shaders.emplace(id, objects);
        }
        catch (...)
        {
            glDeleteProgram(objects.Program);
            throw;
        }
        shader.Value = id;
        return true;
    }

    void GraphicsDevice::DestroyShader(ShaderHandle shader) noexcept
    {
        if (!IsReady() || !shader || !m_Impl->MakeCurrent())
            return;
        const auto iterator = m_Impl->Shaders.find(shader.Value);
        if (iterator == m_Impl->Shaders.end())
            return;
        glDeleteProgram(iterator->second.Program);
        m_Impl->Shaders.erase(iterator);
    }

    bool GraphicsDevice::HasShader(ShaderHandle shader) const noexcept
    {
        return IsReady() && shader && m_Impl->Shaders.contains(shader.Value);
    }

    bool GraphicsDevice::CreateTexture2D(
        int width,
        int height,
        std::span<const std::uint8_t> rgbaPixels,
        TextureHandle& texture,
        std::string* error)
    {
        texture = {};
        if (error)
            error->clear();
        if (!IsReady() || !m_Impl->MakeCurrent())
        {
            if (error)
                *error = "Graphics device is not initialized.";
            return false;
        }
        if (width <= 0 || height <= 0)
        {
            if (error)
                *error = "Texture dimensions must be positive.";
            return false;
        }
        const auto pixelWidth = static_cast<std::size_t>(width);
        const auto pixelHeight = static_cast<std::size_t>(height);
        if (pixelWidth > std::numeric_limits<std::size_t>::max() / pixelHeight / 4 ||
            rgbaPixels.size() != pixelWidth * pixelHeight * 4)
        {
            if (error)
                *error = "Texture pixel data does not match its RGBA8 dimensions.";
            return false;
        }

        GLint maximumSize = 0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maximumSize);
        if (width > maximumSize || height > maximumSize)
        {
            if (error)
                *error = "Texture dimensions exceed the device limit.";
            return false;
        }

        ClearGraphicsErrors();
        GLuint object = 0;
        glGenTextures(1, &object);
        if (!object)
        {
            if (error)
                *error = "OpenGL could not allocate a texture.";
            return false;
        }
        glBindTexture(GL_TEXTURE_2D, object);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgbaPixels.data());
        glGenerateMipmap(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, 0);
        if (glGetError() != GL_NO_ERROR)
        {
            glDeleteTextures(1, &object);
            if (error)
                *error = "OpenGL failed while uploading texture data.";
            return false;
        }

        const auto id = NextResourceId();
        try
        {
            m_Impl->Textures.emplace(id, object);
        }
        catch (...)
        {
            glDeleteTextures(1, &object);
            throw;
        }
        texture.Value = id;
        return true;
    }

    void GraphicsDevice::DestroyTexture(TextureHandle texture) noexcept
    {
        if (!IsReady() || !texture || !m_Impl->MakeCurrent())
            return;
        const auto found = m_Impl->Textures.find(texture.Value);
        if (found == m_Impl->Textures.end())
            return;
        glDeleteTextures(1, &found->second);
        m_Impl->Textures.erase(found);
    }

    bool GraphicsDevice::HasTexture(TextureHandle texture) const noexcept
    {
        return IsReady() && texture && m_Impl->Textures.contains(texture.Value);
    }

    bool GraphicsDevice::DrawMesh(
        MeshHandle mesh,
        ShaderHandle shader,
        TextureHandle texture,
        GraphicsColor tint,
        const Math::Matrix4& model,
        const Math::Matrix4& view,
        const Math::Matrix4& projection) noexcept
    {
        if (!HasMesh(mesh) || !HasShader(shader) || (texture && !HasTexture(texture)) || !m_Impl->MakeCurrent())
            return false;
        ClearGraphicsErrors();
        const auto& meshObjects = m_Impl->Meshes.at(mesh.Value);
        const auto& shaderObjects = m_Impl->Shaders.at(shader.Value);
        glUseProgram(shaderObjects.Program);
        glUniformMatrix4fv(shaderObjects.ModelLocation, 1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix4fv(shaderObjects.ViewLocation, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(shaderObjects.ProjectionLocation, 1, GL_FALSE, glm::value_ptr(projection));
        glUniform4f(shaderObjects.TintLocation, tint.R, tint.G, tint.B, tint.A);
        glUniform1i(shaderObjects.HasTextureLocation, texture ? 1 : 0);
        glUniform1i(shaderObjects.TextureLocation, 0);
        glActiveTexture(GL_TEXTURE0);
        const auto textureFound = texture ? m_Impl->Textures.find(texture.Value) : m_Impl->Textures.end();
        glBindTexture(GL_TEXTURE_2D, texture ? textureFound->second : 0);
        glBindVertexArray(meshObjects.VertexArray);
        glDrawElements(GL_TRIANGLES, meshObjects.IndexCount, GL_UNSIGNED_INT, nullptr);
        glBindVertexArray(0);
        glBindTexture(GL_TEXTURE_2D, 0);
        return glGetError() == GL_NO_ERROR;
    }
}
