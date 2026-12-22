#include <Renderer/Renderer.h>
#include <Scene/Scene.h>

#include <catch2/catch_test_macros.hpp>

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
