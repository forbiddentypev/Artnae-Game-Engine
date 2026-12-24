#include <Renderer/Renderer.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <glad/gl.h>

#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

namespace
{
    void RequireMaterialDisplay()
    {
        if (!std::getenv("MF_REQUIRE_GRAPHICS_TEST") && !std::getenv("DISPLAY") &&
            !std::getenv("WAYLAND_DISPLAY"))
            SKIP("No display available for material graphics tests.");
    }

    std::array<unsigned char, 4> ReadMaterialPixel(const Mofai::RenderTargetView& view, int x, int y)
    {
        std::array<unsigned char, 4> pixel{};
        GLint previous = 0;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previous);
        GLuint framebuffer = 0;
        glGenFramebuffers(1, &framebuffer);
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
            static_cast<GLuint>(view.Texture), 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE)
            glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
        glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(previous));
        glDeleteFramebuffers(1, &framebuffer);
        return pixel;
    }

    constexpr const char* MaterialVertexShader = R"glsl(
#version 330 core
layout(location=0) in vec3 p;
layout(location=2) in vec2 uv;
uniform mat4 u_Model, u_View, u_Projection;
out vec2 v_Uv;
void main() {
    v_Uv = uv;
    gl_Position = u_Projection * u_View * u_Model * vec4(p, 1.0);
}
)glsl";

    constexpr const char* MaterialFragmentShader = R"glsl(
#version 330 core
in vec2 v_Uv;
uniform sampler2D u_NormalMap;
uniform int u_HasNormalMap;
uniform vec3 u_EmissiveColor;
uniform float u_Metallic, u_Roughness, u_Opacity;
out vec4 FragColor;
void main() {
    vec3 n = u_HasNormalMap != 0 ? texture(u_NormalMap, v_Uv).rgb : vec3(0.0);
    FragColor = vec4(n.r, u_Metallic, u_Roughness, u_Opacity + u_EmissiveColor.r * 0.1);
}
)glsl";

    void WriteFile(const std::filesystem::path& path, const std::string& contents)
    {
        std::filesystem::create_directories(path.parent_path());
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output.write(contents.data(), static_cast<std::streamsize>(contents.size()));
        REQUIRE(output.good());
    }
}

TEST_CASE("Renderer binds normal maps and extended material uniforms and tracks texture ownership")
{
    using namespace Mofai;
    RequireMaterialDisplay();
    Window window;
    Renderer renderer;
    std::string error;
    REQUIRE(window.Create(WindowProperties{"Material pipeline test", 64, 64, false, true}, &error));
    REQUIRE(renderer.Create(window, &error));

    RenderTargetHandle target;
    RenderTargetView view;
    REQUIRE(renderer.CreateRenderTarget(32, 32, target, &error));
    REQUIRE(renderer.GetRenderTargetView(target, view));

    constexpr RenderColor White{1, 1, 1, 1};
    constexpr std::array<RenderVertex, 4> vertices{{
        {{-1, -1, 0}, White, {0, 0}},
        {{ 1, -1, 0}, White, {1, 0}},
        {{ 1,  1, 0}, White, {1, 1}},
        {{-1,  1, 0}, White, {0, 1}}
    }};
    constexpr std::array<std::uint32_t, 6> indices{0, 1, 2, 0, 2, 3};
    MeshHandle mesh;
    REQUIRE(renderer.CreateMesh(vertices, indices, mesh, &error));
    ShaderHandle shader;
    REQUIRE(renderer.CreateShader(MaterialVertexShader, MaterialFragmentShader, shader, &error));

    const std::array<std::uint8_t, 4> normalPixels{102, 204, 51, 255};
    TextureHandle normalMap;
    REQUIRE(renderer.CreateTexture(1, 1, normalPixels, normalMap, &error));
    MaterialHandle material;
    MaterialDescription description;
    description.Shader = shader;
    description.NormalMap = normalMap;
    description.Emissive = {0.5f, 0.0f, 0.0f, 1.0f};
    description.Metallic = 0.7f;
    description.Roughness = 0.25f;
    description.Opacity = 0.8f;
    REQUIRE(renderer.CreateMaterial(description, material, &error));

    const Math::Matrix4 identity{1.0f};
    REQUIRE(renderer.BeginRenderTarget(target, {0, 0, 0, 1}));
    REQUIRE(renderer.DrawMesh(mesh, material, identity, identity, identity));
    REQUIRE(renderer.EndRenderTarget());
    const auto pixel = ReadMaterialPixel(view, 16, 16);
    REQUIRE(pixel[0] == Catch::Approx(102).margin(2));
    REQUIRE(pixel[1] == Catch::Approx(178).margin(2));
    REQUIRE(pixel[2] == Catch::Approx(64).margin(2));
    REQUIRE(pixel[3] == Catch::Approx(217).margin(2));

    REQUIRE_FALSE(renderer.DestroyTexture(normalMap, &error));
    REQUIRE(error.find("material") != std::string::npos);
    renderer.DestroyMaterial(material);
    REQUIRE(renderer.DestroyTexture(normalMap, &error));
    REQUIRE(renderer.DestroyShader(shader, &error));
    renderer.DestroyMesh(mesh);
    renderer.DestroyRenderTarget(target);

    // A .artmat file with extended properties loads and renders through CreateMaterialFromFile.
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "mofai_material_graphics_test";
    std::error_code filesystemError;
    std::filesystem::remove_all(root, filesystemError);
    WriteFile(root / "material.vert", MaterialVertexShader);
    WriteFile(root / "material.frag", MaterialFragmentShader);
    {
        std::filesystem::create_directories(root);
        std::ofstream ppm(root / "normal.ppm", std::ios::binary | std::ios::trunc);
        ppm << "P6\n1 1\n255\n";
        const char bytes[] = {102, (char)204, 51};
        ppm.write(bytes, 3);
    }
    WriteFile(root / "pipeline.artmat",
        "vertex = material.vert\n"
        "fragment = material.frag\n"
        "normal = normal.ppm\n"
        "tint = 1, 1, 1, 1\n"
        "emissive = 0.5, 0.0, 0.0, 1.0\n"
        "metallic = 0.7\n"
        "roughness = 0.25\n"
        "opacity = 0.8\n");

    REQUIRE(renderer.CreateRenderTarget(32, 32, target, &error));
    REQUIRE(renderer.GetRenderTargetView(target, view));
    REQUIRE(renderer.CreateMesh(vertices, indices, mesh, &error));
    MaterialHandle fileMaterial;
    REQUIRE(renderer.CreateMaterialFromFile(root / "pipeline.artmat", fileMaterial, &error));
    REQUIRE(renderer.BeginRenderTarget(target, {0, 0, 0, 1}));
    REQUIRE(renderer.DrawMesh(mesh, fileMaterial, identity, identity, identity));
    REQUIRE(renderer.EndRenderTarget());
    const auto filePixel = ReadMaterialPixel(view, 16, 16);
    REQUIRE(filePixel[0] == Catch::Approx(102).margin(2));
    REQUIRE(filePixel[1] == Catch::Approx(178).margin(2));
    REQUIRE(filePixel[2] == Catch::Approx(64).margin(2));
    REQUIRE(filePixel[3] == Catch::Approx(217).margin(2));
    renderer.DestroyMaterial(fileMaterial);
    renderer.DestroyMesh(mesh);
    renderer.DestroyRenderTarget(target);
    std::filesystem::remove_all(root, filesystemError);
}
