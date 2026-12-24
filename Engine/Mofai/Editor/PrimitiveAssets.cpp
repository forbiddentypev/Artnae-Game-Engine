#include "PrimitiveAssets.h"

#include <Resources/MaterialFile.h>
#include <Resources/Resources.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>
#include <system_error>
#include <utility>
#include <vector>

namespace Mofai::Editor
{
    namespace
    {
        constexpr const char* DefaultMaterialFileName = "DefaultLit.artmat";
        constexpr const char* DefaultVertexShaderFileName = "DefaultLit.vert";
        constexpr const char* DefaultFragmentShaderFileName = "DefaultLit.frag";

        constexpr const char* DefaultVertexShader = R"glsl(#version 330 core
layout (location = 0) in vec3 a_Position;
layout (location = 1) in vec4 a_Color;
layout (location = 2) in vec2 a_TexCoord;
layout (location = 3) in vec3 a_Normal;
layout (location = 4) in vec3 a_Tangent;
layout (location = 5) in vec3 a_Bitangent;

uniform mat4 u_Model;
uniform mat4 u_View;
uniform mat4 u_Projection;

out vec4 v_Color;
out vec2 v_TexCoord;
out vec3 v_WorldPosition;
out vec3 v_WorldNormal;
out vec3 v_WorldTangent;
out vec3 v_WorldBitangent;
out float v_HasNormal;
out float v_HasTangent;

void main()
{
    vec4 world = u_Model * vec4(a_Position, 1.0);
    mat3 normalMatrix = mat3(transpose(inverse(u_Model)));
    v_WorldPosition = world.xyz;
    v_WorldNormal = normalMatrix * a_Normal;
    v_WorldTangent = normalMatrix * a_Tangent;
    v_WorldBitangent = normalMatrix * a_Bitangent;
    v_HasNormal = dot(a_Normal, a_Normal) > 1e-8 ? 1.0 : 0.0;
    v_HasTangent = dot(a_Tangent, a_Tangent) > 1e-8 && dot(a_Bitangent, a_Bitangent) > 1e-8 ? 1.0 : 0.0;
    v_Color = a_Color;
    v_TexCoord = a_TexCoord;
    gl_Position = u_Projection * u_View * world;
}
)glsl";

        constexpr const char* DefaultFragmentShader = R"glsl(#version 330 core
in vec4 v_Color;
in vec2 v_TexCoord;
in vec3 v_WorldPosition;
in vec3 v_WorldNormal;
in vec3 v_WorldTangent;
in vec3 v_WorldBitangent;
in float v_HasNormal;
in float v_HasTangent;

uniform vec4 u_Tint;
uniform sampler2D u_Texture;
uniform int u_HasTexture;
uniform sampler2D u_NormalMap;
uniform int u_HasNormalMap;
uniform vec3 u_EmissiveColor;
uniform float u_Metallic;
uniform float u_Roughness;
uniform float u_Opacity;
uniform vec3 u_CameraPosition;
uniform vec3 u_AmbientColor;
uniform vec3 u_DirectionalLightDirection;
uniform vec3 u_DirectionalLightColor;
uniform mat4 u_ShadowMatrix;
uniform sampler2D u_ShadowMap;
uniform bool u_HasShadowMap;
uniform float u_ShadowBias;
uniform float u_ShadowStrength;

out vec4 FragColor;

float SampleShadow(vec3 worldPosition, vec3 normal, float NdotL)
{
    if (!u_HasShadowMap || u_ShadowStrength <= 0.0)
        return 0.0;
    vec3 biasedWorld = worldPosition + normal * u_ShadowBias * (2.0 - NdotL);
    vec4 clip = u_ShadowMatrix * vec4(biasedWorld, 1.0);
    if (abs(clip.w) < 1e-6)
        return 0.0;
    vec3 p = clip.xyz / clip.w * 0.5 + 0.5;
    if (p.z <= 0.0 || p.z >= 1.0 || any(lessThan(p.xy, vec2(0.0))) ||
        any(greaterThan(p.xy, vec2(1.0))))
        return 0.0;
    vec2 texel = 1.0 / vec2(textureSize(u_ShadowMap, 0));
    float bias = max(u_ShadowBias * (1.0 - NdotL), 0.0005);
    float shadow = 0.0;
    for (int x = -1; x <= 1; ++x)
        for (int y = -1; y <= 1; ++y)
            shadow += p.z - bias > texture(u_ShadowMap, p.xy + vec2(x, y) * texel).r ? 1.0 : 0.0;
    return shadow / 9.0 * clamp(u_ShadowStrength, 0.0, 1.0);
}

void main()
{
    vec4 base = v_Color * u_Tint;
    if (u_HasTexture != 0)
        base *= texture(u_Texture, v_TexCoord);

    vec3 normal;
    if (v_HasNormal >= 0.5)
    {
        normal = normalize(v_WorldNormal);
    }
    else
    {
        normal = normalize(cross(dFdx(v_WorldPosition), dFdy(v_WorldPosition)));
        if (!gl_FrontFacing)
            normal = -normal;
    }

    if (u_HasNormalMap != 0)
    {
        vec3 mapNormal = texture(u_NormalMap, v_TexCoord).xyz * 2.0 - 1.0;
        if (v_HasTangent >= 0.5)
        {
            vec3 tangent = normalize(v_WorldTangent - normal * dot(normal, v_WorldTangent));
            vec3 bitangent = normalize(v_WorldBitangent);
            normal = normalize(tangent * mapNormal.x + bitangent * mapNormal.y + normal * mapNormal.z);
        }
        else
        {
            vec3 helper = abs(normal.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
            vec3 tangent = normalize(cross(helper, normal));
            vec3 bitangent = cross(normal, tangent);
            normal = normalize(tangent * mapNormal.x + bitangent * mapNormal.y + normal * mapNormal.z);
        }
    }

    vec3 lightDirection = length(u_DirectionalLightDirection) > 1e-5
        ? normalize(-u_DirectionalLightDirection)
        : vec3(0.0, 1.0, 0.0);
    vec3 toCamera = u_CameraPosition - v_WorldPosition;
    vec3 viewDirection = length(toCamera) > 1e-5 ? normalize(toCamera) : vec3(0.0, 0.0, 1.0);
    vec3 halfDirection = normalize(lightDirection + viewDirection);

    float metallic = clamp(u_Metallic, 0.0, 1.0);
    float roughness = clamp(u_Roughness, 0.04, 1.0);
    float NdotL = max(dot(normal, lightDirection), 0.0);
    float NdotV = max(dot(normal, viewDirection), 1e-4);
    float NdotH = max(dot(normal, halfDirection), 0.0);

    vec3 diffuseColor = base.rgb * (1.0 - metallic);
    vec3 F0 = mix(vec3(0.04), base.rgb, metallic);
    vec3 light = diffuseColor * u_DirectionalLightColor;
    float alpha = roughness * roughness;
    float alphaSquared = alpha * alpha;
    float denominator = NdotH * NdotH * (alphaSquared - 1.0) + 1.0;
    float distribution = alphaSquared / (3.14159265 * denominator * denominator + 1e-5);
    float k = (roughness + 1.0) * (roughness + 1.0) / 8.0;
    float geometry = (NdotL / (NdotL * (1.0 - k) + k + 1e-5)) *
        (NdotV / (NdotV * (1.0 - k) + k + 1e-5));
    vec3 fresnel = F0 + (1.0 - F0) * pow(1.0 - max(dot(halfDirection, viewDirection), 0.0), 5.0);
    vec3 specular = distribution * geometry * fresnel / (4.0 * NdotL * NdotV + 1e-4);
    vec3 ambient = (diffuseColor + F0 * metallic) * u_AmbientColor;
    float shadow = SampleShadow(v_WorldPosition, normal, NdotL);
    vec3 direct = light * NdotL + specular * u_DirectionalLightColor * NdotL;
    vec3 color = ambient + (1.0 - shadow) * direct + u_EmissiveColor;
    FragColor = vec4(color, clamp(base.a * u_Opacity, 0.0, 1.0));
}
)glsl";

        std::string DefaultMaterialText(
            const std::filesystem::path& materialRelative,
            const std::filesystem::path& vertexRelative,
            const std::filesystem::path& fragmentRelative)
        {
            MaterialFileData data;
            data.VertexShader = MakeProjectRelativeReference(materialRelative, vertexRelative).generic_string();
            data.FragmentShader = MakeProjectRelativeReference(materialRelative, fragmentRelative).generic_string();
            data.Tint = {0.82f, 0.84f, 0.88f, 1.0f};
            data.Emissive = {0.0f, 0.0f, 0.0f, 1.0f};
            data.Metallic = 0.0f;
            data.Roughness = 0.65f;
            data.Opacity = 1.0f;
            return SerializeMaterialFileText(data);
        }

        constexpr float Pi = 3.14159265358979323846f;

        struct Vertex
        {
            Math::Vector3 Position;
            Math::Vector3 Normal;
            Math::Vector2 TexCoord;
        };

        float LengthSquared(const Math::Vector3& value) noexcept
        {
            return value.x * value.x + value.y * value.y + value.z * value.z;
        }

        Math::Vector3 Cross(const Math::Vector3& left, const Math::Vector3& right) noexcept
        {
            return {left.y * right.z - left.z * right.y,
                left.z * right.x - left.x * right.z,
                left.x * right.y - left.y * right.x};
        }

        float Dot(const Math::Vector3& left, const Math::Vector3& right) noexcept
        {
            return left.x * right.x + left.y * right.y + left.z * right.z;
        }

        Math::Vector3 Normalize(const Math::Vector3& value) noexcept
        {
            const float lengthSquared = LengthSquared(value);
            if (lengthSquared <= 1e-20f)
                return {0.0f, 1.0f, 0.0f};
            const float inverseLength = 1.0f / std::sqrt(lengthSquared);
            return value * inverseLength;
        }

        class ObjMeshBuilder
        {
        public:
            void AddTriangle(Vertex a, Vertex b, Vertex c, const Math::Vector3& expectedNormal)
            {
                double area = 0.0;
                {
                    const Math::Vector3 e1 = b.Position - a.Position;
                    const Math::Vector3 e2 = c.Position - a.Position;
                    const Math::Vector3 faceNormal = Cross(e1, e2);
                    area = Dot(faceNormal, expectedNormal);
                }
                // Degenerate pole triangles are omitted; winding follows outward normals.
                const Math::Vector3 e1 = b.Position - a.Position;
                const Math::Vector3 e2 = c.Position - a.Position;
                const Math::Vector3 faceNormal = Cross(e1, e2);
                if (LengthSquared(faceNormal) <= 1e-16f)
                    return;
                if (area < 0.0)
                    std::swap(b, c);
                m_Triangles.push_back({a, b, c});
            }

            void AddQuad(
                Vertex a,
                Vertex b,
                Vertex c,
                Vertex d,
                const Math::Vector3& expectedNormal)
            {
                AddTriangle(a, b, c, expectedNormal);
                AddTriangle(a, c, d, expectedNormal);
            }

            [[nodiscard]] std::string ToObj(std::string_view name) const
            {
                std::ostringstream output;
                output.imbue(std::locale::classic());
                output << std::setprecision(9);
                output << "# Mofai generated primitive: " << name << '\n';
                output << "o " << name << '\n';

                const std::size_t vertexCount = m_Triangles.size() * 3u;
                for (const auto& triangle : m_Triangles)
                {
                    for (const Vertex& vertex : triangle)
                    {
                        output << "v " << vertex.Position.x << ' ' << vertex.Position.y << ' '
                               << vertex.Position.z << '\n';
                    }
                }
                for (const auto& triangle : m_Triangles)
                {
                    for (const Vertex& vertex : triangle)
                    {
                        output << "vt " << vertex.TexCoord.x << ' ' << vertex.TexCoord.y << '\n';
                    }
                }
                for (const auto& triangle : m_Triangles)
                {
                    for (const Vertex& vertex : triangle)
                    {
                        output << "vn " << vertex.Normal.x << ' ' << vertex.Normal.y << ' '
                               << vertex.Normal.z << '\n';
                    }
                }
                for (std::size_t triangleIndex = 0; triangleIndex < m_Triangles.size(); ++triangleIndex)
                {
                    const std::size_t base = triangleIndex * 3u + 1u;
                    output << "f " << base << '/' << base << '/' << base << ' '
                           << (base + 1u) << '/' << (base + 1u) << '/' << (base + 1u) << ' '
                           << (base + 2u) << '/' << (base + 2u) << '/' << (base + 2u) << '\n';
                }
                (void)vertexCount;
                return output.str();
            }

        private:
            std::vector<std::array<Vertex, 3>> m_Triangles;
        };

        void AddFace(
            ObjMeshBuilder& builder,
            const Math::Vector3& center,
            const Math::Vector3& right,
            const Math::Vector3& up,
            const Math::Vector3& normal)
        {
            constexpr float half = 0.5f;
            const Vertex bottomLeft{center - right * half - up * half, normal, {0.0f, 0.0f}};
            const Vertex bottomRight{center + right * half - up * half, normal, {1.0f, 0.0f}};
            const Vertex topRight{center + right * half + up * half, normal, {1.0f, 1.0f}};
            const Vertex topLeft{center - right * half + up * half, normal, {0.0f, 1.0f}};
            builder.AddQuad(bottomLeft, bottomRight, topRight, topLeft, normal);
        }

        void BuildCube(ObjMeshBuilder& builder)
        {
            constexpr float half = 0.5f;
            AddFace(builder, {half, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f});
            AddFace(builder, {-half, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f}, {-1.0f, 0.0f, 0.0f});
            AddFace(builder, {0.0f, half, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f});
            AddFace(builder, {0.0f, -half, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, -1.0f, 0.0f});
            AddFace(builder, {0.0f, 0.0f, half}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f});
            AddFace(builder, {0.0f, 0.0f, -half}, {-1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, -1.0f});
        }

        struct LatitudeRing
        {
            float Y = 0.0f;
            float Radius = 0.0f;
            float NormalY = 1.0f;
            float NormalRadial = 0.0f;
        };

        void EmitLatitudeSurface(
            ObjMeshBuilder& builder,
            const std::vector<LatitudeRing>& rings,
            int slices)
        {
            if (rings.size() < 2 || slices < 3)
                return;
            const auto vertexAt = [&rings](const LatitudeRing& ring, std::size_t ringIndex,
                                      float angle, float u) -> Vertex {
                const float cosine = std::cos(angle);
                const float sine = std::sin(angle);
                const Math::Vector3 radialDirection{cosine, 0.0f, sine};
                const Math::Vector3 position{
                    radialDirection.x * ring.Radius, ring.Y, radialDirection.z * ring.Radius};
                const Math::Vector3 normal = Normalize(
                    radialDirection * ring.NormalRadial + Math::Vector3{0.0f, ring.NormalY, 0.0f});
                const float v = 1.0f - static_cast<float>(ringIndex) /
                    static_cast<float>(rings.size() - 1u);
                return Vertex{position, normal, {u, v}};
            };

            for (std::size_t ringIndex = 0; ringIndex + 1u < rings.size(); ++ringIndex)
            {
                const LatitudeRing& upper = rings[ringIndex];
                const LatitudeRing& lower = rings[ringIndex + 1u];
                for (int slice = 0; slice < slices; ++slice)
                {
                    const float u0 = static_cast<float>(slice) / static_cast<float>(slices);
                    const float u1 = static_cast<float>(slice + 1) / static_cast<float>(slices);
                    const float angle0 = 2.0f * Pi * u0;
                    const float angle1 = 2.0f * Pi * u1;
                    const Vertex topLeft = vertexAt(upper, ringIndex, angle0, u0);
                    const Vertex topRight = vertexAt(upper, ringIndex, angle1, u1);
                    const Vertex bottomRight = vertexAt(lower, ringIndex + 1u, angle1, u1);
                    const Vertex bottomLeft = vertexAt(lower, ringIndex + 1u, angle0, u0);
                    const Math::Vector3 expectedNormal = Normalize(
                        topLeft.Normal + topRight.Normal + bottomRight.Normal + bottomLeft.Normal);
                    builder.AddQuad(topLeft, topRight, bottomRight, bottomLeft, expectedNormal);
                }
            }
        }

        void BuildSphere(ObjMeshBuilder& builder)
        {
            constexpr int stacks = 16;
            constexpr int slices = 24;
            constexpr float radius = 0.5f;
            std::vector<LatitudeRing> rings;
            rings.reserve(stacks + 1);
            for (int stack = 0; stack <= stacks; ++stack)
            {
                const float theta = Pi * static_cast<float>(stack) / static_cast<float>(stacks);
                const float cosine = std::cos(theta);
                const float sine = std::sin(theta);
                rings.push_back({radius * cosine, radius * sine, cosine, sine});
            }
            EmitLatitudeSurface(builder, rings, slices);
        }

        void BuildCapsule(ObjMeshBuilder& builder)
        {
            constexpr int hemisphereStacks = 8;
            constexpr int slices = 24;
            constexpr float radius = 0.35f;
            constexpr float halfSegment = 0.5f - radius;
            std::vector<LatitudeRing> rings;
            rings.reserve(static_cast<std::size_t>(hemisphereStacks * 2 + 2));
            for (int stack = 0; stack <= hemisphereStacks; ++stack)
            {
                const float theta = (Pi * 0.5f) * static_cast<float>(stack) /
                    static_cast<float>(hemisphereStacks);
                const float cosine = std::cos(theta);
                const float sine = std::sin(theta);
                rings.push_back({halfSegment + radius * cosine, radius * sine, cosine, sine});
            }
            rings.push_back({-halfSegment, radius, 0.0f, 1.0f});
            for (int stack = 1; stack <= hemisphereStacks; ++stack)
            {
                const float theta = Pi * 0.5f + (Pi * 0.5f) * static_cast<float>(stack) /
                    static_cast<float>(hemisphereStacks);
                const float cosine = std::cos(theta);
                const float sine = std::sin(theta);
                rings.push_back({-halfSegment + radius * cosine, radius * sine, cosine, sine});
            }
            EmitLatitudeSurface(builder, rings, slices);
        }

        void BuildCylinder(ObjMeshBuilder& builder)
        {
            constexpr int slices = 24;
            constexpr float radius = 0.5f;
            constexpr float halfHeight = 0.5f;
            for (int slice = 0; slice < slices; ++slice)
            {
                const float u0 = static_cast<float>(slice) / static_cast<float>(slices);
                const float u1 = static_cast<float>(slice + 1) / static_cast<float>(slices);
                const float angle0 = 2.0f * Pi * u0;
                const float angle1 = 2.0f * Pi * u1;
                const Math::Vector3 radial0{std::cos(angle0), 0.0f, std::sin(angle0)};
                const Math::Vector3 radial1{std::cos(angle1), 0.0f, std::sin(angle1)};
                const Vertex bottom0{
                    {radial0.x * radius, -halfHeight, radial0.z * radius}, radial0, {u0, 0.0f}};
                const Vertex bottom1{
                    {radial1.x * radius, -halfHeight, radial1.z * radius}, radial1, {u1, 0.0f}};
                const Vertex top1{
                    {radial1.x * radius, halfHeight, radial1.z * radius}, radial1, {u1, 1.0f}};
                const Vertex top0{
                    {radial0.x * radius, halfHeight, radial0.z * radius}, radial0, {u0, 1.0f}};
                builder.AddQuad(bottom0, bottom1, top1, top0, Normalize(radial0 + radial1));

                const Math::Vector3 cap0{radial0.x * radius, 0.0f, radial0.z * radius};
                const Math::Vector3 cap1{radial1.x * radius, 0.0f, radial1.z * radius};
                const Math::Vector3 topCenter{0.0f, halfHeight, 0.0f};
                const Math::Vector3 bottomCenter{0.0f, -halfHeight, 0.0f};
                const Vertex topRing0{{cap0.x, halfHeight, cap0.z}, {0.0f, 1.0f, 0.0f},
                    {0.5f + 0.5f * radial0.x, 0.5f + 0.5f * radial0.z}};
                const Vertex topRing1{{cap1.x, halfHeight, cap1.z}, {0.0f, 1.0f, 0.0f},
                    {0.5f + 0.5f * radial1.x, 0.5f + 0.5f * radial1.z}};
                builder.AddTriangle(
                    Vertex{topCenter, {0.0f, 1.0f, 0.0f}, {0.5f, 0.5f}},
                    topRing0, topRing1, {0.0f, 1.0f, 0.0f});

                const Vertex bottomRing0{{cap0.x, -halfHeight, cap0.z}, {0.0f, -1.0f, 0.0f},
                    {0.5f + 0.5f * radial0.x, 0.5f - 0.5f * radial0.z}};
                const Vertex bottomRing1{{cap1.x, -halfHeight, cap1.z}, {0.0f, -1.0f, 0.0f},
                    {0.5f + 0.5f * radial1.x, 0.5f - 0.5f * radial1.z}};
                builder.AddTriangle(
                    Vertex{bottomCenter, {0.0f, -1.0f, 0.0f}, {0.5f, 0.5f}},
                    bottomRing0, bottomRing1, {0.0f, -1.0f, 0.0f});
            }
        }

        void BuildPlane(ObjMeshBuilder& builder)
        {
            AddFace(builder, {0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f});
        }

        void BuildQuad(ObjMeshBuilder& builder)
        {
            AddFace(builder, {0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f});
        }

        bool EnsureTextFile(
            const std::filesystem::path& path,
            std::string_view contents,
            bool& written,
            std::string* error)
        {
            written = false;
            std::error_code filesystemError;
            const bool exists = std::filesystem::exists(path, filesystemError);
            if (filesystemError)
            {
                if (error)
                    *error = "Could not inspect generated asset path " + path.string() + ": " +
                        filesystemError.message();
                return false;
            }
            if (exists)
            {
                const bool regular = std::filesystem::is_regular_file(path, filesystemError);
                if (filesystemError || !regular)
                {
                    if (error)
                        *error = "Generated asset path exists but is not a regular file: " + path.string();
                    return false;
                }
                return true;
            }

            const std::filesystem::path parent = path.parent_path();
            if (!parent.empty())
            {
                std::filesystem::create_directories(parent, filesystemError);
                if (filesystemError)
                {
                    if (error)
                        *error = "Could not create directory " + parent.string() + ": " +
                            filesystemError.message();
                    return false;
                }
            }

            {
                std::ofstream output(path, std::ios::binary | std::ios::trunc);
                if (!output)
                {
                    if (error)
                        *error = "Could not write generated asset " + path.string();
                    return false;
                }
                output.write(contents.data(), static_cast<std::streamsize>(contents.size()));
                output.flush();
                if (!output.good())
                {
                    output.close();
                    std::error_code removeError;
                    std::filesystem::remove(path, removeError);
                    if (error)
                        *error = "Failed while writing generated asset " + path.string();
                    return false;
                }
            }
            written = true;
            return true;
        }

        std::filesystem::path PrimitiveModelRelativePath(
            PrimitiveType type,
            const ProjectResourceLocations& locations)
        {
            return (locations.PrimitiveModels() /
                (std::string{GetPrimitiveDefaultName(type)} + ".obj")).lexically_normal();
        }

        ProjectResourceLocations DefaultLocationsForRegistry(const AssetRegistry& registry)
        {
            return ResolveProjectLocations(ProjectSettings{}, registry.GetRoot());
        }
    }

    std::string_view GetPrimitiveDisplayName(PrimitiveType type) noexcept
    {
        switch (type)
        {
            case PrimitiveType::Cube: return "Cube / Box";
            case PrimitiveType::Sphere: return "Sphere";
            case PrimitiveType::Cylinder: return "Cylinder";
            case PrimitiveType::Capsule: return "Capsule";
            case PrimitiveType::Plane: return "Plane";
            case PrimitiveType::Quad: return "Quad";
        }
        return "Unknown";
    }

    std::string_view GetPrimitiveDefaultName(PrimitiveType type) noexcept
    {
        switch (type)
        {
            case PrimitiveType::Cube: return "Cube";
            case PrimitiveType::Sphere: return "Sphere";
            case PrimitiveType::Cylinder: return "Cylinder";
            case PrimitiveType::Capsule: return "Capsule";
            case PrimitiveType::Plane: return "Plane";
            case PrimitiveType::Quad: return "Quad";
        }
        return "Primitive";
    }

    Math::Vector3 GetPrimitiveDefaultPosition(PrimitiveType type) noexcept
    {
        switch (type)
        {
            case PrimitiveType::Cube:
            case PrimitiveType::Sphere:
            case PrimitiveType::Cylinder:
            case PrimitiveType::Capsule:
            case PrimitiveType::Quad:
                return {0.0f, 0.5f, 0.0f};
            case PrimitiveType::Plane:
                return {0.0f, 0.0f, 0.0f};
        }
        return {0.0f, 0.5f, 0.0f};
    }

    std::string_view GetDefaultLitVertexShaderSource() noexcept
    {
        return DefaultVertexShader;
    }

    std::string_view GetDefaultLitFragmentShaderSource() noexcept
    {
        return DefaultFragmentShader;
    }

    std::string GeneratePrimitiveObj(PrimitiveType type)
    {
        ObjMeshBuilder builder;
        switch (type)
        {
            case PrimitiveType::Cube: BuildCube(builder); break;
            case PrimitiveType::Sphere: BuildSphere(builder); break;
            case PrimitiveType::Cylinder: BuildCylinder(builder); break;
            case PrimitiveType::Capsule: BuildCapsule(builder); break;
            case PrimitiveType::Plane: BuildPlane(builder); break;
            case PrimitiveType::Quad: BuildQuad(builder); break;
        }
        return builder.ToObj(GetPrimitiveDefaultName(type));
    }

    bool EnsureDefaultPrimitiveMaterial(
        AssetRegistry& registry,
        AssetId& outMaterial,
        std::string* error)
    {
        return EnsureDefaultPrimitiveMaterial(
            registry, DefaultLocationsForRegistry(registry), outMaterial, error);
    }

    bool EnsureDefaultPrimitiveMaterial(
        AssetRegistry& registry,
        const ProjectResourceLocations& locations,
        AssetId& outMaterial,
        std::string* error)
    {
        outMaterial = {};
        if (error)
            error->clear();
        if (!registry.IsInitialized())
        {
            if (error)
                *error = "Asset registry is not initialized with a project root.";
            return false;
        }

        const std::filesystem::path root = registry.GetRoot();
        const std::filesystem::path vertexRelative =
            (locations.Shaders / DefaultVertexShaderFileName).lexically_normal();
        const std::filesystem::path fragmentRelative =
            (locations.Shaders / DefaultFragmentShaderFileName).lexically_normal();
        const std::filesystem::path materialRelative =
            (locations.Materials / DefaultMaterialFileName).lexically_normal();
        const std::string materialText = DefaultMaterialText(materialRelative, vertexRelative, fragmentRelative);
        const std::array<std::pair<std::filesystem::path, std::string_view>, 3> files{{
            {vertexRelative, DefaultVertexShader},
            {fragmentRelative, DefaultFragmentShader},
            {materialRelative, materialText}
        }};
        bool anyWritten = false;
        for (const auto& [relativePath, contents] : files)
        {
            bool written = false;
            std::string message;
            if (!EnsureTextFile(root / relativePath, contents, written, &message))
            {
                if (error)
                    *error = message;
                return false;
            }
            anyWritten = anyWritten || written;
        }

        const auto recordsReady = [&]() {
            const AssetRecord* material = registry.FindByPath(materialRelative);
            return material && material->Type == AssetType::Material &&
                registry.FindByPath(vertexRelative) &&
                registry.FindByPath(fragmentRelative);
        };
        if (anyWritten || !recordsReady())
        {
            std::string message;
            if (!registry.Scan(&message) || !registry.Save(&message))
            {
                if (error)
                    *error = "Could not register the default primitive material: " + message;
                return false;
            }
        }

        const AssetRecord* materialRecord = registry.FindByPath(materialRelative);
        if (!materialRecord || materialRecord->Type != AssetType::Material)
        {
            if (error)
                *error = "Default primitive material is not registered as a material asset.";
            return false;
        }

        outMaterial = materialRecord->Id;
        ResourceManager validation;
        validation.Initialize(&registry, root);
        std::string message;
        const ResourceHandle handle = validation.LoadAsset<MaterialData>(outMaterial, &message);
        if (!handle || !validation.Get<MaterialData>(handle))
        {
            if (error)
                *error = "Default primitive material could not be loaded: " + message;
            return false;
        }
        validation.Release(handle);
        return true;
    }

    bool EnsurePrimitiveAssets(
        AssetRegistry& registry,
        PrimitiveType type,
        PrimitiveAssetIds& outAssets,
        std::string* error)
    {
        return EnsurePrimitiveAssets(
            registry, type, DefaultLocationsForRegistry(registry), outAssets, error);
    }

    bool EnsurePrimitiveAssets(
        AssetRegistry& registry,
        PrimitiveType type,
        const ProjectResourceLocations& locations,
        PrimitiveAssetIds& outAssets,
        std::string* error)
    {
        outAssets = {};
        if (error)
            error->clear();
        if (!registry.IsInitialized())
        {
            if (error)
                *error = "Asset registry is not initialized with a project root.";
            return false;
        }

        const std::filesystem::path root = registry.GetRoot();
        const std::filesystem::path modelRelative = PrimitiveModelRelativePath(type, locations);
        const std::filesystem::path vertexRelative =
            (locations.Shaders / DefaultVertexShaderFileName).lexically_normal();
        const std::filesystem::path fragmentRelative =
            (locations.Shaders / DefaultFragmentShaderFileName).lexically_normal();
        const std::filesystem::path materialRelative =
            (locations.Materials / DefaultMaterialFileName).lexically_normal();
        bool anyWritten = false;
        bool written = false;
        const auto ensure = [&](const std::filesystem::path& relativePath,
                                std::string_view contents) -> bool {
            std::string message;
            if (!EnsureTextFile(root / relativePath, contents, written, &message))
            {
                if (error)
                    *error = message;
                return false;
            }
            anyWritten = anyWritten || written;
            return true;
        };

        if (!EnsureDefaultPrimitiveMaterial(registry, locations, outAssets.Material, error) ||
            !ensure(modelRelative, GeneratePrimitiveObj(type)))
            return false;

        const AssetRecord* modelRecord = registry.FindByPath(modelRelative);
        const AssetRecord* materialRecord = registry.FindByPath(materialRelative);
        const bool recordsReady = modelRecord && modelRecord->Type == AssetType::Model &&
            materialRecord && materialRecord->Type == AssetType::Material &&
            registry.FindByPath(vertexRelative) != nullptr &&
            registry.FindByPath(fragmentRelative) != nullptr;
        if (anyWritten || !recordsReady)
        {
            std::string scanError;
            if (!registry.Scan(&scanError))
            {
                if (error)
                    *error = "Could not register generated primitive assets: " + scanError;
                return false;
            }
            std::string saveError;
            if (!registry.Save(&saveError))
            {
                if (error)
                    *error = "Could not save generated primitive assets: " + saveError;
                return false;
            }
            modelRecord = registry.FindByPath(modelRelative);
            materialRecord = registry.FindByPath(materialRelative);
        }
        if (!modelRecord || modelRecord->Type != AssetType::Model)
        {
            if (error)
                *error = "Generated primitive model is not registered as a model asset: " +
                    modelRelative.generic_string();
            return false;
        }
        if (!materialRecord || materialRecord->Type != AssetType::Material)
        {
            if (error)
                *error = "Default primitive material is not registered as a material asset: " +
                    materialRelative.generic_string();
            return false;
        }

        outAssets.Model = modelRecord->Id;
        outAssets.Material = materialRecord->Id;

        ResourceManager validation;
        validation.Initialize(&registry, root);
        std::string loadError;
        const ResourceHandle model = validation.LoadAsset<ModelData>(outAssets.Model, &loadError);
        if (!model || !validation.Get<ModelData>(model))
        {
            if (error)
                *error = "Generated primitive model could not be loaded: " + loadError;
            return false;
        }
        const ResourceHandle material = validation.LoadAsset<MaterialData>(outAssets.Material, &loadError);
        if (!material || !validation.Get<MaterialData>(material))
        {
            if (error)
                *error = "Default primitive material could not be loaded: " + loadError;
            return false;
        }
        validation.Release(model);
        validation.Release(material);
        return true;
    }
}
