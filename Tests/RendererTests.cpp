#include <Renderer/Renderer.h>
#include <Scene/Scene.h>

#include <catch2/catch_test_macros.hpp>

#include <limits>

TEST_CASE("MeshRenderer defaults to visible runtime handles")
{
    Mofai::MeshRenderer renderer;
    REQUIRE_FALSE(renderer.Mesh);
    REQUIRE_FALSE(renderer.Material);
    REQUIRE(renderer.Visible);
    REQUIRE(renderer.CastShadows);
}

TEST_CASE("Renderer::DrawScene reports zero drawn objects for missing or invalid scene draws")
{
    Mofai::Renderer renderer;
    Mofai::Scene scene;
    const Mofai::Math::Matrix4 identity{1.0f};

    REQUIRE(renderer.DrawScene(scene, identity, identity) == 0);

    const auto invalidHandles = scene.CreateEntity();
    auto& invalidRenderer = scene.GetRegistry().Emplace<Mofai::MeshRenderer>(invalidHandles);
    invalidRenderer.Mesh = Mofai::MeshHandle{1001};
    invalidRenderer.Material = Mofai::MaterialHandle{2002};
    REQUIRE(renderer.DrawScene(scene, identity, identity) == 0);

    const auto hidden = scene.CreateEntity();
    auto& hiddenRenderer = scene.GetRegistry().Emplace<Mofai::MeshRenderer>(hidden);
    hiddenRenderer.Mesh = Mofai::MeshHandle{3003};
    hiddenRenderer.Material = Mofai::MaterialHandle{4004};
    hiddenRenderer.Visible = false;
    REQUIRE(renderer.DrawScene(scene, identity, identity) == 0);
}

TEST_CASE("Renderer post-process settings validate ranges and reject unready devices")
{
    Mofai::PostProcessSettings settings;
    REQUIRE(settings.IsValid());
    REQUIRE_FALSE(settings.Enabled);

    auto invalid = settings;
    invalid.Exposure = -0.1f;
    REQUIRE_FALSE(invalid.IsValid());
    invalid = settings;
    invalid.Exposure = 16.1f;
    REQUIRE_FALSE(invalid.IsValid());
    invalid = settings;
    invalid.Exposure = std::numeric_limits<float>::quiet_NaN();
    REQUIRE_FALSE(invalid.IsValid());
    invalid = settings;
    invalid.Gamma = 0.05f;
    REQUIRE_FALSE(invalid.IsValid());
    invalid = settings;
    invalid.Gamma = std::numeric_limits<float>::infinity();
    REQUIRE_FALSE(invalid.IsValid());
    invalid = settings;
    invalid.Saturation = -0.01f;
    REQUIRE_FALSE(invalid.IsValid());
    invalid = settings;
    invalid.Saturation = 4.1f;
    REQUIRE_FALSE(invalid.IsValid());
    invalid = settings;
    invalid.VignetteStrength = 1.01f;
    REQUIRE_FALSE(invalid.IsValid());
    invalid = settings;
    invalid.ToneMapping = static_cast<Mofai::ToneMappingMode>(7);
    REQUIRE_FALSE(invalid.IsValid());

    Mofai::Renderer renderer;
    std::string error;
    REQUIRE_FALSE(renderer.PostProcess({}, {}, settings, &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE(renderer.GetRenderStatistics() == Mofai::RenderStatistics{});
    renderer.ResetRenderStatistics();
    REQUIRE(renderer.GetRenderStatistics().OpaqueDraws == 0);
}
