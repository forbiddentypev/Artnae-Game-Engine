#include <Math/Math.h>
#include <Renderer/Camera.h>
#include <Scene/Transform.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>

TEST_CASE("Math vectors support expected arithmetic")
{
    const Artnae::Math::Vector3 a{1.0f, 2.0f, 3.0f};
    const Artnae::Math::Vector3 b{2.0f, 1.0f, 0.0f};
    const auto result = a + b;
    REQUIRE(result.x == Catch::Approx(3.0f));
    REQUIRE(result.y == Catch::Approx(3.0f));
    REQUIRE(result.z == Catch::Approx(3.0f));
}

TEST_CASE("Transform matrix applies translation")
{
    Artnae::Transform transform;
    transform.Position = {2.0f, -1.0f, 4.0f};
    const auto transformedOrigin = transform.GetMatrix() * Artnae::Math::Vector4{0.0f, 0.0f, 0.0f, 1.0f};
    REQUIRE(transformedOrigin.x == Catch::Approx(2.0f));
    REQUIRE(transformedOrigin.y == Catch::Approx(-1.0f));
    REQUIRE(transformedOrigin.z == Catch::Approx(4.0f));
}

TEST_CASE("Camera produces perspective projection and view matrices")
{
    Artnae::Camera camera;
    camera.SetPerspective(60.0f, 16.0f / 9.0f, 0.1f, 100.0f);
    Artnae::Transform cameraTransform;
    cameraTransform.Position.z = 3.0f;
    const auto clip = camera.GetProjectionMatrix() * camera.GetViewMatrix(cameraTransform) *
        Artnae::Math::Vector4{0.0f, 0.0f, 0.0f, 1.0f};
    REQUIRE(clip.w > 0.0f);
    REQUIRE(std::isfinite(clip.x));
    REQUIRE(std::isfinite(clip.y));
    REQUIRE(std::isfinite(clip.z));
    REQUIRE(std::isfinite(clip.w));
}
