#include <Renderer/Renderer.h>
#include <Scene/Scene.h>

#include <catch2/catch_test_macros.hpp>

TEST_CASE("MeshRenderer defaults to visible runtime handles")
{
    Artnae::MeshRenderer renderer;
    REQUIRE_FALSE(renderer.Mesh);
    REQUIRE_FALSE(renderer.Material);
    REQUIRE(renderer.Visible);
    REQUIRE(renderer.CastShadows);
}

TEST_CASE("Renderer::DrawScene reports zero drawn objects for missing or invalid scene draws")
{
    Artnae::Renderer renderer;
    Artnae::Scene scene;
    const Artnae::Math::Matrix4 identity{1.0f};

    REQUIRE(renderer.DrawScene(scene, identity, identity) == 0);

    const auto invalidHandles = scene.CreateEntity();
    auto& invalidRenderer = scene.GetRegistry().Emplace<Artnae::MeshRenderer>(invalidHandles);
    invalidRenderer.Mesh = Artnae::MeshHandle{1001};
    invalidRenderer.Material = Artnae::MaterialHandle{2002};
    REQUIRE(renderer.DrawScene(scene, identity, identity) == 0);

    const auto hidden = scene.CreateEntity();
    auto& hiddenRenderer = scene.GetRegistry().Emplace<Artnae::MeshRenderer>(hidden);
    hiddenRenderer.Mesh = Artnae::MeshHandle{3003};
    hiddenRenderer.Material = Artnae::MaterialHandle{4004};
    hiddenRenderer.Visible = false;
    REQUIRE(renderer.DrawScene(scene, identity, identity) == 0);
}
