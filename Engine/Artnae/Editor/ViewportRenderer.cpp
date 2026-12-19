#include "ViewportRenderer.h"

#include "ViewportController.h"

#include <Scene/Scene.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <string>

namespace Artnae::Editor
{
    namespace
    {
        constexpr RenderColor ViewportClearColor{0.035f, 0.055f, 0.09f, 1.0f};

        bool IsFiniteColor(const RenderColor& color) noexcept
        {
            return std::isfinite(color.R) && std::isfinite(color.G) &&
                std::isfinite(color.B) && std::isfinite(color.A);
        }

        bool IsValidColor(const RenderColor& color) noexcept
        {
            if (!IsFiniteColor(color))
                return false;
            return color.R >= 0.0f && color.R <= 1.0f &&
                color.G >= 0.0f && color.G <= 1.0f &&
                color.B >= 0.0f && color.B <= 1.0f &&
                color.A >= 0.0f && color.A <= 1.0f;
        }

        std::string FormatFloat(float value)
        {
            std::ostringstream out;
            out << std::fixed << std::setprecision(6) << value;
            return out.str();
        }

        std::string FormatVec3(const RenderColor& color)
        {
            return "vec3(" + FormatFloat(color.R) + ", " + FormatFloat(color.G) + ", " +
                FormatFloat(color.B) + ")";
        }

        std::string FormatVec4(const RenderColor& color)
        {
            return "vec4(" + FormatFloat(color.R) + ", " + FormatFloat(color.G) + ", " +
                FormatFloat(color.B) + ", " + FormatFloat(color.A) + ")";
        }

        const char* const SkyVertexShaderSource = R"glsl(
#version 330 core
layout (location = 0) in vec3 a_Position;
out vec2 v_Ndc;
void main()
{
    v_Ndc = a_Position.xy;
    gl_Position = vec4(a_Position.xy, 0.0, 1.0);
}
)glsl";

        std::string BuildSkyFragmentShader(const ViewportEnvironmentSettings& settings)
        {
            std::ostringstream source;
            source << "#version 330 core\n"
                << "in vec2 v_Ndc;\n"
                << "uniform mat4 u_View;\n"
                << "uniform mat4 u_Projection;\n"
                << "out vec4 FragColor;\n"
                << "const vec3 kZenith = " << FormatVec3(settings.SkyZenithColor) << ";\n"
                << "const vec3 kHorizon = " << FormatVec3(settings.SkyHorizonColor) << ";\n"
                << "const vec3 kBelow = " << FormatVec3(settings.SkyBelowHorizonColor) << ";\n"
                << R"glsl(
vec3 Unproject(vec2 ndc, float z)
{
    vec4 world = inverse(u_Projection * u_View) * vec4(ndc, z, 1.0);
    return world.xyz / world.w;
}

void main()
{
    vec3 nearPoint = Unproject(v_Ndc, -1.0);
    vec3 farPoint = Unproject(v_Ndc, 1.0);
    vec3 direction = normalize(farPoint - nearPoint);
    vec3 color;
    if (direction.y >= 0.0)
    {
        float gradient = pow(clamp(direction.y, 0.0, 1.0), 0.5);
        color = mix(kHorizon, kZenith, gradient);
    }
    else
    {
        float fall = smoothstep(0.0, 0.35, -direction.y);
        color = mix(kHorizon, kBelow, fall);
    }
    FragColor = vec4(color, 1.0);
}
)glsl";
            return source.str();
        }

        const char* const GroundVertexShaderSource = R"glsl(
#version 330 core
layout (location = 0) in vec3 a_Position;
uniform mat4 u_Model;
uniform mat4 u_View;
uniform mat4 u_Projection;
out vec3 v_World;
void main()
{
    vec4 world = u_Model * vec4(a_Position, 1.0);
    v_World = world.xyz;
    gl_Position = u_Projection * u_View * world;
}
)glsl";

        std::string BuildGroundFragmentShader(const ViewportEnvironmentSettings& settings)
        {
            std::ostringstream source;
            source << "#version 330 core\n"
                << "in vec3 v_World;\n"
                << "out vec4 FragColor;\n"
                << "const vec4 kGround = " << FormatVec4(settings.GroundColor) << ";\n"
                << "const float kFadeStart = " << FormatFloat(settings.GroundFadeStart) << ";\n"
                << "const float kHalfExtent = " << FormatFloat(settings.GroundHalfExtent) << ";\n"
                << R"glsl(
void main()
{
    float radial = length(v_World.xz);
    float fade = 1.0 - smoothstep(kFadeStart, kHalfExtent, radial);
    if (fade <= 0.001)
        discard;
    FragColor = vec4(kGround.rgb, kGround.a * fade);
}
)glsl";
            return source.str();
        }

        const char* const GridVertexShaderSource = R"glsl(
#version 330 core
layout (location = 0) in vec3 a_Position;
out vec2 v_Ndc;
void main()
{
    v_Ndc = a_Position.xy;
    gl_Position = vec4(a_Position.xy, 0.0, 1.0);
}
)glsl";

        std::string BuildGridFragmentShader(const ViewportEnvironmentSettings& settings)
        {
            std::ostringstream source;
            source << "#version 330 core\n"
                << "in vec2 v_Ndc;\n"
                << "uniform mat4 u_View;\n"
                << "uniform mat4 u_Projection;\n"
                << "out vec4 FragColor;\n"
                << "const vec4 kMinor = " << FormatVec4(settings.GridMinorColor) << ";\n"
                << "const vec4 kMajor = " << FormatVec4(settings.GridMajorColor) << ";\n"
                << "const vec3 kAxisX = " << FormatVec3(settings.AxisXColor) << ";\n"
                << "const vec3 kAxisZ = " << FormatVec3(settings.AxisZColor) << ";\n"
                << "const float kAxisXAlpha = " << FormatFloat(settings.AxisXColor.A) << ";\n"
                << "const float kAxisZAlpha = " << FormatFloat(settings.AxisZColor.A) << ";\n"
                << "const float kMinorSpacing = " << FormatFloat(settings.GridMinorSpacing) << ";\n"
                << "const float kMajorSpacing = " << FormatFloat(settings.GridMajorSpacing) << ";\n"
                << "const float kFadeStart = " << FormatFloat(settings.GridFadeStart) << ";\n"
                << "const float kFadeEnd = " << FormatFloat(settings.GridFadeEnd) << ";\n"
                << R"glsl(
vec3 Unproject(vec2 ndc, float z)
{
    vec4 world = inverse(u_Projection * u_View) * vec4(ndc, z, 1.0);
    return world.xyz / world.w;
}

float GridLine(vec2 coordinate, float widthPixels)
{
    vec2 derivative = max(fwidth(coordinate), vec2(1e-6));
    vec2 cell = abs(fract(coordinate - 0.5) - 0.5) / derivative;
    float distancePixels = min(cell.x, cell.y);
    return 1.0 - smoothstep(0.0, widthPixels, distancePixels);
}

void main()
{
    vec3 nearPoint = Unproject(v_Ndc, -1.0);
    vec3 farPoint = Unproject(v_Ndc, 1.0);
    vec3 direction = normalize(farPoint - nearPoint);
    if (direction.y >= -1e-6)
        discard;

    float travel = -nearPoint.y / direction.y;
    if (travel <= 0.0 || !(travel < 1.0e7))
        discard;

    vec3 hit = nearPoint + direction * travel;
    vec3 cameraPosition = (inverse(u_View) * vec4(0.0, 0.0, 0.0, 1.0)).xyz;
    float viewDistance = length(hit - cameraPosition);
    float fade = 1.0 - smoothstep(kFadeStart, kFadeEnd, viewDistance);
    if (fade <= 0.001)
        discard;

    float minor = GridLine(hit.xz / kMinorSpacing, 1.1);
    float major = GridLine(hit.xz / kMajorSpacing, 1.8);
    float xAxis = 1.0 - smoothstep(0.0, 1.8, abs(hit.z) / max(fwidth(hit.z), 1e-6));
    float zAxis = 1.0 - smoothstep(0.0, 1.8, abs(hit.x) / max(fwidth(hit.x), 1e-6));

    vec3 color = kMinor.rgb;
    float alpha = minor * kMinor.a;
    if (major > 0.0)
    {
        color = mix(color, kMajor.rgb, major);
        alpha = max(alpha, major * kMajor.a);
    }
    if (xAxis > 0.0)
    {
        color = mix(color, kAxisX, xAxis);
        alpha = max(alpha, xAxis * kAxisXAlpha);
    }
    if (zAxis > 0.0)
    {
        color = mix(color, kAxisZ, zAxis);
        alpha = max(alpha, zAxis * kAxisZAlpha);
    }
    if (alpha <= 0.001)
        discard;

    vec4 clip = u_Projection * u_View * vec4(hit, 1.0);
    float depth = clamp((clip.z / clip.w) * 0.5 + 0.5, 0.0, 1.0);
    gl_FragDepth = depth;
    FragColor = vec4(color, alpha * fade);
}
)glsl";
            return source.str();
        }

        std::array<RenderVertex, 3> MakeFullscreenTriangle() noexcept
        {
            constexpr RenderColor white{1.0f, 1.0f, 1.0f, 1.0f};
            return {{
                {{-1.0f, -1.0f, 0.0f}, white, {0.0f, 0.0f}},
                {{ 3.0f, -1.0f, 0.0f}, white, {2.0f, 0.0f}},
                {{-1.0f,  3.0f, 0.0f}, white, {0.0f, 2.0f}}
            }};
        }

        std::array<RenderVertex, 4> MakeGroundQuad(float halfExtent) noexcept
        {
            constexpr RenderColor white{1.0f, 1.0f, 1.0f, 1.0f};
            return {{
                {{-halfExtent, 0.0f, -halfExtent}, white, {0.0f, 0.0f}},
                {{ halfExtent, 0.0f, -halfExtent}, white, {1.0f, 0.0f}},
                {{ halfExtent, 0.0f,  halfExtent}, white, {1.0f, 1.0f}},
                {{-halfExtent, 0.0f,  halfExtent}, white, {0.0f, 1.0f}}
            }};
        }

        void SetError(std::string* error, const std::string& message)
        {
            if (error)
                *error = message;
        }
    }

    std::size_t ViewportEnvironmentResourceHandles::Count() const noexcept
    {
        return (SkyShader ? 1u : 0u) + (GroundShader ? 1u : 0u) + (GridShader ? 1u : 0u) +
            (SkyMaterial ? 1u : 0u) + (GroundMaterial ? 1u : 0u) + (GridMaterial ? 1u : 0u) +
            (FullscreenMesh ? 1u : 0u) + (GroundMesh ? 1u : 0u);
    }

    bool ViewportEnvironmentResourceHandles::IsComplete() const noexcept
    {
        return Count() == 8;
    }

    ViewportEnvironmentResourceHandles ViewportRenderer::GetEnvironmentResourceHandles() const noexcept
    {
        return {
            .SkyShader = m_SkyShader,
            .GroundShader = m_GroundShader,
            .GridShader = m_GridShader,
            .SkyMaterial = m_SkyMaterial,
            .GroundMaterial = m_GroundMaterial,
            .GridMaterial = m_GridMaterial,
            .FullscreenMesh = m_FullscreenMesh,
            .GroundMesh = m_GroundMesh
        };
    }

    bool ViewportEnvironmentSettings::IsValid() const noexcept
    {
        if (!IsValidColor(SkyZenithColor) || !IsValidColor(SkyHorizonColor) ||
            !IsValidColor(SkyBelowHorizonColor) || !IsValidColor(GroundColor) ||
            !IsValidColor(GridMinorColor) || !IsValidColor(GridMajorColor) ||
            !IsValidColor(AxisXColor) || !IsValidColor(AxisZColor))
            return false;
        if (!std::isfinite(GroundHalfExtent) || GroundHalfExtent <= 0.0f ||
            !std::isfinite(GroundFadeStart) || GroundFadeStart < 0.0f ||
            GroundFadeStart >= GroundHalfExtent)
            return false;
        if (!std::isfinite(GridMinorSpacing) || GridMinorSpacing <= 0.0f ||
            !std::isfinite(GridMajorSpacing) || GridMajorSpacing < GridMinorSpacing)
            return false;
        if (!std::isfinite(GridFadeStart) || GridFadeStart < 0.0f ||
            !std::isfinite(GridFadeEnd) || GridFadeEnd <= GridFadeStart)
            return false;
        return true;
    }

    float ViewportEnvironmentSettings::ComputeGridFade(float distance) const noexcept
    {
        if (!std::isfinite(distance) || distance >= GridFadeEnd)
            return 0.0f;
        if (distance <= GridFadeStart)
            return 1.0f;
        const float span = GridFadeEnd - GridFadeStart;
        if (!std::isfinite(span) || span <= 0.0f)
            return 0.0f;
        const float t = std::clamp((distance - GridFadeStart) / span, 0.0f, 1.0f);
        return 1.0f - t * t * (3.0f - 2.0f * t);
    }

    float ViewportEnvironmentSettings::ComputeGroundFade(float radialDistance) const noexcept
    {
        if (!std::isfinite(radialDistance) || radialDistance >= GroundHalfExtent)
            return 0.0f;
        if (radialDistance <= GroundFadeStart)
            return 1.0f;
        const float span = GroundHalfExtent - GroundFadeStart;
        if (!std::isfinite(span) || span <= 0.0f)
            return 0.0f;
        const float t = std::clamp((radialDistance - GroundFadeStart) / span, 0.0f, 1.0f);
        return 1.0f - t * t * (3.0f - 2.0f * t);
    }

    bool ViewportRenderer::CreateEnvironmentShader(
        Renderer& renderer,
        std::string_view vertexSource,
        std::string_view fragmentSource,
        ShaderHandle& shader,
        std::string& error)
    {
        if (m_ShaderCreationCallback)
            return m_ShaderCreationCallback(
                renderer, vertexSource, fragmentSource, shader, &error);
        return renderer.CreateShader(vertexSource, fragmentSource, shader, &error);
    }

    void ViewportRenderer::TryDestroyResources(Renderer& renderer) noexcept
    {
        if (renderer.IsReady())
        {
            if (m_SkyMaterial)
                renderer.DestroyMaterial(m_SkyMaterial);
            if (m_GroundMaterial)
                renderer.DestroyMaterial(m_GroundMaterial);
            if (m_GridMaterial)
                renderer.DestroyMaterial(m_GridMaterial);
            if (m_SkyShader)
                (void)renderer.DestroyShader(m_SkyShader);
            if (m_GroundShader)
                (void)renderer.DestroyShader(m_GroundShader);
            if (m_GridShader)
                (void)renderer.DestroyShader(m_GridShader);
            if (m_FullscreenMesh)
                renderer.DestroyMesh(m_FullscreenMesh);
            if (m_GroundMesh)
                renderer.DestroyMesh(m_GroundMesh);
        }
        m_SkyMaterial = {};
        m_GroundMaterial = {};
        m_GridMaterial = {};
        m_SkyShader = {};
        m_GroundShader = {};
        m_GridShader = {};
        m_FullscreenMesh = {};
        m_GroundMesh = {};
        m_EnvironmentReady = false;
    }

    bool ViewportRenderer::Initialize(Renderer& renderer, std::string* error)
    {
        return Initialize(renderer, ViewportEnvironmentSettings{}, error);
    }

    bool ViewportRenderer::Initialize(
        Renderer& renderer,
        const ViewportEnvironmentSettings& settings,
        std::string* error)
    {
        if (error)
            error->clear();
        if (!renderer.IsReady())
        {
            SetError(error, "Viewport renderer requires an initialized Renderer.");
            return false;
        }
        if (m_Initialized)
        {
            SetError(error, "Viewport renderer is already initialized.");
            return false;
        }

        // Baseline clear + scene rendering remains usable even if environment resources
        // cannot be created, so callers can keep the viewport safe while reporting failure.
        m_Initialized = true;
        m_EnvironmentReady = false;
        m_Settings = settings;
        if (!settings.IsValid())
        {
            SetError(error, "Viewport environment settings are invalid.");
            return false;
        }

        std::string resourceError;
        const auto fullscreenVertices = MakeFullscreenTriangle();
        const std::array<std::uint32_t, 3> fullscreenIndices{0, 1, 2};
        if (!renderer.CreateMesh(
                fullscreenVertices, fullscreenIndices, m_FullscreenMesh, &resourceError))
        {
            SetError(error, "Could not create viewport fullscreen mesh: " + resourceError);
            TryDestroyResources(renderer);
            return false;
        }
        const auto groundVertices = MakeGroundQuad(settings.GroundHalfExtent);
        const std::array<std::uint32_t, 6> groundIndices{0, 1, 2, 0, 2, 3};
        if (!renderer.CreateMesh(groundVertices, groundIndices, m_GroundMesh, &resourceError))
        {
            SetError(error, "Could not create viewport ground mesh: " + resourceError);
            TryDestroyResources(renderer);
            return false;
        }

        const std::string skyFragment = BuildSkyFragmentShader(settings);
        if (!CreateEnvironmentShader(
                renderer, SkyVertexShaderSource, skyFragment, m_SkyShader, resourceError))
        {
            SetError(error, "Could not create viewport sky shader: " + resourceError);
            TryDestroyResources(renderer);
            return false;
        }
        const std::string groundFragment = BuildGroundFragmentShader(settings);
        if (!CreateEnvironmentShader(
                renderer, GroundVertexShaderSource, groundFragment, m_GroundShader, resourceError))
        {
            SetError(error, "Could not create viewport ground shader: " + resourceError);
            TryDestroyResources(renderer);
            return false;
        }
        const std::string gridFragment = BuildGridFragmentShader(settings);
        if (!CreateEnvironmentShader(
                renderer, GridVertexShaderSource, gridFragment, m_GridShader, resourceError))
        {
            SetError(error, "Could not create viewport grid shader: " + resourceError);
            TryDestroyResources(renderer);
            return false;
        }

        constexpr MaterialDescription whiteMaterial{
            .Shader = {},
            .Tint = RenderColor{1.0f, 1.0f, 1.0f, 1.0f},
            .Texture = {}
        };
        auto material = whiteMaterial;
        material.Shader = m_SkyShader;
        if (!renderer.CreateMaterial(material, m_SkyMaterial, &resourceError))
        {
            SetError(error, "Could not create viewport sky material: " + resourceError);
            TryDestroyResources(renderer);
            return false;
        }
        material.Shader = m_GroundShader;
        if (!renderer.CreateMaterial(material, m_GroundMaterial, &resourceError))
        {
            SetError(error, "Could not create viewport ground material: " + resourceError);
            TryDestroyResources(renderer);
            return false;
        }
        material.Shader = m_GridShader;
        if (!renderer.CreateMaterial(material, m_GridMaterial, &resourceError))
        {
            SetError(error, "Could not create viewport grid material: " + resourceError);
            TryDestroyResources(renderer);
            return false;
        }

        m_EnvironmentReady = true;
        return true;
    }

    void ViewportRenderer::Shutdown(Renderer& renderer) noexcept
    {
        TryDestroyResources(renderer);
        m_ShaderCreationCallback = {};
        m_Initialized = false;
    }

    bool ViewportRenderer::Render(
        Renderer& renderer,
        RenderTargetHandle target,
        const Scene* scene,
        const ViewportController& controller,
        std::string* error) noexcept
    {
        if (error)
            error->clear();
        if (!m_Initialized)
        {
            SetError(error, "Viewport renderer is not initialized.");
            return false;
        }
        if (!renderer.IsReady() || !renderer.HasRenderTarget(target))
        {
            SetError(error, "Viewport render target is unavailable.");
            return false;
        }
        if (!renderer.BeginRenderTarget(target, ViewportClearColor))
        {
            SetError(error, "Could not begin the viewport render target.");
            return false;
        }

        const EditorCamera& camera = controller.GetCamera();
        const Math::Matrix4& view = camera.GetViewMatrix();
        const Math::Matrix4& projection = camera.GetProjectionMatrix();
        const Math::Matrix4 identity{1.0f};
        bool drawSucceeded = true;

        auto failRender = [&](const std::string& message) {
            if (drawSucceeded)
            {
                drawSucceeded = false;
                SetError(error, message);
            }
        };

        if (m_EnvironmentReady)
        {
            // Pass order: sky (depth off/write off) -> opaque scene -> ground -> grid.
            if (!renderer.DrawMesh(
                    m_FullscreenMesh, m_SkyMaterial, identity, view, projection,
                    DrawState{false, false, false}))
            {
                failRender("Could not draw the viewport sky pass.");
            }
            if (drawSucceeded && scene)
            {
                (void)renderer.DrawScene(*scene, view, projection);
            }
            if (drawSucceeded && !renderer.DrawMesh(
                    m_GroundMesh, m_GroundMaterial, identity, view, projection,
                    DrawState{
                        .DepthTest = true,
                        .DepthWrite = true,
                        .Blend = true,
                        .CullBackFace = false,
                        .PolygonOffset = true,
                        .PolygonOffsetFactor = 1.0f,
                        .PolygonOffsetUnits = 1.0f
                    }))
            {
                failRender("Could not draw the viewport ground pass.");
            }
            if (drawSucceeded && !renderer.DrawMesh(
                    m_FullscreenMesh, m_GridMaterial, identity, view, projection,
                    DrawState{
                        .DepthTest = true,
                        .DepthWrite = false,
                        .Blend = true,
                        .CullBackFace = false,
                        .PolygonOffset = false,
                        .PolygonOffsetFactor = 0.0f,
                        .PolygonOffsetUnits = 0.0f
                    }))
            {
                failRender("Could not draw the viewport grid pass.");
            }
        }
        else if (scene)
        {
            // Fallback when environment resources failed to initialize.
            (void)renderer.DrawScene(*scene, view, projection);
        }

        const bool ended = renderer.EndRenderTarget();
        if (!ended && drawSucceeded)
            SetError(error, "Could not end the viewport render target.");
        return drawSucceeded && ended;
    }
}
