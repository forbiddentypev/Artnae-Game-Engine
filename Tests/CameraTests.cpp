#include <Editor/CameraDebug.h>
#include <Editor/Editor.h>
#include <Editor/ObjectCreationWindow.h>
#include <Editor/ViewportPicking.h>
#include <Runtime/RuntimeComponents.h>
#include <Scene/CameraUtils.h>
#include <Scene/Scene.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    bool ConsoleContains(const std::vector<std::string>& messages, const std::string& needle)
    {
        for (const std::string& message : messages)
        {
            if (message.find(needle) != std::string::npos)
                return true;
        }
        return false;
    }
}

TEST_CASE("Camera3D creation attaches Camera and enforces one primary camera")
{
    using namespace Mofai;
    Scene scene;
    Editor::Editor editor;
    editor.SetActiveScene(&scene);
    std::string error;
    REQUIRE(editor.CreateCamera3D(&error));
    REQUIRE(error.empty());
    const Entity first = editor.GetSelection();
    REQUIRE(first);
    REQUIRE(scene.GetName(first) == "Camera3D");
    REQUIRE(scene.GetRegistry().Has<Transform>(first));
    REQUIRE(scene.GetRegistry().Has<CameraComponent>(first));
    REQUIRE(scene.GetRegistry().Get<CameraComponent>(first).Primary);
    REQUIRE(FindPrimaryCamera(scene) == first);
    REQUIRE(editor.CanUndo());
    REQUIRE(editor.GetUndoLabel() == "Create Camera3D");

    REQUIRE(editor.CreateCamera3D(&error));
    const Entity second = editor.GetSelection();
    REQUIRE(second != first);
    REQUIRE_FALSE(scene.GetRegistry().Get<CameraComponent>(second).Primary);
    REQUIRE(FindPrimaryCamera(scene) == first);

    // Designating another camera primary clears the previous one.
    REQUIRE(SetPrimaryCamera(scene, second, true));
    REQUIRE_FALSE(scene.GetRegistry().Get<CameraComponent>(first).Primary);
    REQUIRE(scene.GetRegistry().Get<CameraComponent>(second).Primary);
    REQUIRE(FindPrimaryCamera(scene) == second);

    // Primary status can be removed explicitly, leaving no active game camera.
    REQUIRE(SetPrimaryCamera(scene, second, false));
    REQUIRE_FALSE(HasPrimaryCamera(scene));
    REQUIRE_FALSE(FindPrimaryCamera(scene));

    // All projection fields round-trip through the normal scene serialization path.
    auto& camera = scene.GetRegistry().Get<CameraComponent>(second);
    camera.Orthographic = true;
    camera.Primary = true;
    camera.VerticalFovDegrees = 72.5f;
    camera.OrthographicHeight = 14.0f;
    camera.NearPlane = 0.25f;
    camera.FarPlane = 420.0f;
    scene.GetRegistry().Get<Transform>(second).Position = {1.0f, 2.0f, -3.0f};

    std::ostringstream saved;
    REQUIRE(scene.Save(saved, &error));
    REQUIRE(error.empty());
    Scene loaded;
    std::istringstream input(saved.str());
    REQUIRE(loaded.Load(input, &error));
    REQUIRE(error.empty());
    const auto loadedSecond = loaded.FindEntityByName("Camera3D");
    REQUIRE(loadedSecond.has_value());
    // The second camera is the only primary camera, so it is retained on load.
    const Entity loadedPrimary = FindPrimaryCamera(loaded);
    REQUIRE(loadedPrimary);
    const auto& loadedCamera = loaded.GetRegistry().Get<CameraComponent>(loadedPrimary);
    REQUIRE(loadedCamera.Orthographic);
    REQUIRE(loadedCamera.Primary);
    REQUIRE(loadedCamera.VerticalFovDegrees == Catch::Approx(72.5f));
    REQUIRE(loadedCamera.OrthographicHeight == Catch::Approx(14.0f));
    REQUIRE(loadedCamera.NearPlane == Catch::Approx(0.25f));
    REQUIRE(loadedCamera.FarPlane == Catch::Approx(420.0f));
}

TEST_CASE("Camera duplication deletion and scene loading never keep conflicting primaries")
{
    using namespace Mofai;
    Scene scene;
    Editor::Editor editor;
    editor.SetActiveScene(&scene);
    REQUIRE(editor.CreateCamera3D());
    const Entity original = editor.GetSelection();
    REQUIRE(scene.GetRegistry().Get<CameraComponent>(original).Primary);

    std::string error;
    REQUIRE(editor.DuplicateSelected(&error));
    REQUIRE(error.empty());
    const Entity duplicate = editor.GetSelection();
    REQUIRE(duplicate != original);
    REQUIRE(scene.GetRegistry().Has<CameraComponent>(duplicate));
    REQUIRE_FALSE(scene.GetRegistry().Get<CameraComponent>(duplicate).Primary);
    REQUIRE(FindPrimaryCamera(scene) == original);

    // Deleting the primary camera clears primary state and gives useful feedback.
    REQUIRE(editor.SetSelection(original));
    REQUIRE(editor.DeleteSelected(&error));
    REQUIRE_FALSE(scene.GetRegistry().IsAlive(original));
    REQUIRE_FALSE(HasPrimaryCamera(scene));
    REQUIRE(ConsoleContains(editor.GetConsoleMessages(), "Deleted the Primary camera"));

    // A scene authored with conflicting primaries is normalized during load with a warning.
    scene.GetRegistry().Get<CameraComponent>(duplicate).Primary = true;
    REQUIRE(editor.CreateCamera3D(&error));
    const Entity third = editor.GetSelection();
    scene.GetRegistry().Get<CameraComponent>(third).Primary = true;
    std::ostringstream saved;
    REQUIRE(scene.Save(saved, &error));
    Scene loaded;
    std::vector<std::string> warnings;
    std::istringstream input(saved.str());
    REQUIRE(loaded.Load(input, &error, &warnings));
    REQUIRE(FindPrimaryCamera(loaded));
    std::size_t primaryCount = 0;
    for (const Entity entity : loaded.GetEntities())
    {
        if (loaded.GetRegistry().Has<CameraComponent>(entity) &&
            loaded.GetRegistry().Get<CameraComponent>(entity).Primary)
            ++primaryCount;
    }
    REQUIRE(primaryCount == 1);
    REQUIRE_FALSE(warnings.empty());
    REQUIRE(warnings.front().find("primary cameras") != std::string::npos);
}

TEST_CASE("Object creation window creates Camera3D through the Cameras category")
{
    using namespace Mofai;
    Scene scene;
    Editor::Editor editor;
    editor.SetActiveScene(&scene);
    Entity selection;
    Editor::PanelContext context;
    context.Owner = &editor;
    context.ActiveScene = &scene;
    context.Selection = &selection;
    context.ConsoleMessages = nullptr;
    Editor::ObjectCreationWindow window;
    window.Open();
    window.SetSelectedCategory(Editor::ObjectCategory::Cameras);
    REQUIRE(window.CreateCamera3D(context));
    REQUIRE_FALSE(window.IsOpen());
    REQUIRE(window.GetLastError().empty());
    const Entity created = editor.GetSelection();
    REQUIRE(created);
    REQUIRE(scene.GetRegistry().Has<CameraComponent>(created));
    REQUIRE(scene.GetRegistry().Get<CameraComponent>(created).Primary);

    // Missing owner reports an inline error and leaves the window open.
    window.Open();
    context.Owner = nullptr;
    REQUIRE_FALSE(window.CreateCamera3D(context));
    REQUIRE(window.IsOpen());
    REQUIRE_FALSE(window.GetLastError().empty());
    REQUIRE(scene.GetEntities().size() == 1);
}

TEST_CASE("CameraDebug builds icon and accurate frustum geometry for perspective and orthographic cameras")
{
    using namespace Mofai;
    namespace Ed = Mofai::Editor;

    CameraComponent perspective;
    perspective.Orthographic = false;
    perspective.Primary = true;
    perspective.VerticalFovDegrees = 60.0f;
    perspective.NearPlane = 0.5f;
    perspective.FarPlane = 10.0f;
    constexpr float aspect = 16.0f / 9.0f;

    REQUIRE(Ed::IsValidCameraDebugSettings(perspective, aspect));
    REQUIRE_FALSE(Ed::IsValidCameraDebugSettings(perspective, 0.0f));
    CameraComponent invalid = perspective;
    invalid.FarPlane = invalid.NearPlane;
    REQUIRE_FALSE(Ed::IsValidCameraDebugSettings(invalid, aspect));
    invalid = perspective;
    invalid.VerticalFovDegrees = 180.0f;
    REQUIRE_FALSE(Ed::IsValidCameraDebugSettings(invalid, aspect));
    invalid = perspective;
    invalid.NearPlane = -1.0f;
    REQUIRE_FALSE(Ed::IsValidCameraDebugSettings(invalid, aspect));

    // Identity transform: camera faces -Z.
    const Math::Matrix4 identity{1.0f};
    const auto iconLines = Ed::BuildCameraIconLines(perspective, identity, false);
    REQUIRE_FALSE(iconLines.empty());
    float minIconZ = 0.0f;
    float maxIconY = 0.0f;
    for (const auto& line : iconLines)
    {
        minIconZ = std::min({minIconZ, line.Start.z, line.End.z});
        maxIconY = std::max({maxIconY, line.Start.y, line.End.y});
    }
    REQUIRE(minIconZ < -0.5f); // Forward indicator points along -Z.
    REQUIRE(maxIconY > 0.2f);  // Up indicator sits above the lens.

    // Perspective frustum matches exact near/far clipping planes and vertical FOV.
    const auto perspLines = Ed::BuildCameraFrustumLines(perspective, identity, aspect);
    REQUIRE_FALSE(perspLines.empty());
    const float expectedNearHalfH = 0.5f * std::tan(glm::radians(30.0f));
    const float expectedFarHalfH = 10.0f * std::tan(glm::radians(30.0f));
    const float expectedFarHalfW = expectedFarHalfH * aspect;
    bool foundNearTopRight = false;
    bool foundFarTopRight = false;
    for (const auto& line : perspLines)
    {
        auto checkCorner = [](const Math::Vector3& p, float x, float y, float z) {
            return std::abs(p.x - x) < 1e-4f &&
                std::abs(p.y - y) < 1e-4f &&
                std::abs(p.z - z) < 1e-4f;
        };
        if (checkCorner(line.Start, expectedNearHalfH * aspect, expectedNearHalfH, -0.5f) ||
            checkCorner(line.End, expectedNearHalfH * aspect, expectedNearHalfH, -0.5f))
            foundNearTopRight = true;
        if (checkCorner(line.Start, expectedFarHalfW, expectedFarHalfH, -10.0f) ||
            checkCorner(line.End, expectedFarHalfW, expectedFarHalfH, -10.0f))
            foundFarTopRight = true;
    }
    REQUIRE(foundNearTopRight);
    REQUIRE(foundFarTopRight);

    // Orthographic frustum keeps constant half-height/width from near to far.
    CameraComponent ortho = perspective;
    ortho.Orthographic = true;
    ortho.OrthographicHeight = 8.0f;
    const auto orthoLines = Ed::BuildCameraFrustumLines(ortho, identity, 2.0f);
    REQUIRE_FALSE(orthoLines.empty());
    bool foundOrthoNear = false;
    bool foundOrthoFar = false;
    for (const auto& line : orthoLines)
    {
        if (std::abs(line.Start.z - (-0.5f)) < 1e-4f &&
            std::abs(std::abs(line.Start.y) - 4.0f) < 1e-4f &&
            std::abs(std::abs(line.Start.x) - 8.0f) < 1e-4f)
            foundOrthoNear = true;
        if (std::abs(line.Start.z - (-10.0f)) < 1e-4f &&
            std::abs(std::abs(line.Start.y) - 4.0f) < 1e-4f &&
            std::abs(std::abs(line.Start.x) - 8.0f) < 1e-4f)
            foundOrthoFar = true;
    }
    REQUIRE(foundOrthoNear);
    REQUIRE(foundOrthoFar);

    // Transform updates rotate and translate the frustum accurately (non-uniform scale ignored cleanly).
    const Math::Matrix4 moved = glm::translate(identity, Math::Vector3{3.0f, 1.0f, -2.0f}) *
        glm::rotate(identity, glm::radians(-90.0f), Math::Vector3{0.0f, 1.0f, 0.0f}) *
        glm::scale(identity, Math::Vector3{2.0f, 0.5f, 3.0f});
    const auto movedLines = Ed::BuildCameraFrustumLines(ortho, moved, 1.0f);
    REQUIRE_FALSE(movedLines.empty());
    // Rotating local -Z by -90 deg around +Y maps forward to +X.
    float maxX = -std::numeric_limits<float>::infinity();
    for (const auto& line : movedLines)
        maxX = std::max({maxX, line.Start.x, line.End.x});
    REQUIRE(maxX == Catch::Approx(13.0f).margin(0.01f)); // 3.0 + farPlane(10.0)

    // Degenerate transform produces no lines.
    REQUIRE(Ed::BuildCameraIconLines(perspective, Math::Matrix4{0.0f}, true).empty());
    REQUIRE(Ed::BuildCameraFrustumLines(perspective, Math::Matrix4{0.0f}, aspect).empty());
}

TEST_CASE("Scene camera visualization shows icons for all cameras and frustums only when selected")
{
    using namespace Mofai;
    namespace Ed = Mofai::Editor;

    Scene scene;
    const Entity camA = scene.CreateEntity("Camera A");
    auto& a = scene.GetRegistry().Emplace<CameraComponent>(camA);
    a.Primary = true;
    const Entity camB = scene.CreateEntity("Camera B");
    auto& b = scene.GetRegistry().Emplace<CameraComponent>(camB);
    b.Primary = false;
    scene.GetRegistry().Get<Transform>(camB).Position = {4.0f, 0.0f, 0.0f};

    const auto unselected = Ed::BuildSceneCameraDebugLines(scene, {}, 16.0f / 9.0f);
    const auto oneSelected = Ed::BuildSceneCameraDebugLines(scene, {camA}, 16.0f / 9.0f);
    const auto bothSelected = Ed::BuildSceneCameraDebugLines(scene, {camA, camB}, 16.0f / 9.0f);
    REQUIRE_FALSE(unselected.empty());
    REQUIRE(oneSelected.size() > unselected.size());
    REQUIRE(bothSelected.size() > oneSelected.size());

    // Primary camera icon is visually distinct (amber/gold) from secondary camera (cool slate).
    const auto iconA = Ed::BuildCameraIconLines(
        scene.GetRegistry().Get<CameraComponent>(camA), Math::Matrix4{1.0f}, false);
    const auto iconB = Ed::BuildCameraIconLines(
        scene.GetRegistry().Get<CameraComponent>(camB), Math::Matrix4{1.0f}, false);
    REQUIRE(iconA.front().Color.R != iconB.front().Color.R);

    // Editor camera preview toggle defaults off and tracks selected Camera3D entity.
    Ed::Editor editor;
    editor.SetActiveScene(&scene);
    REQUIRE_FALSE(editor.IsCameraPreviewVisible());
    editor.SetCameraPreviewVisible(true);
    REQUIRE(editor.IsCameraPreviewVisible());
    REQUIRE(editor.SetSelection(camA));
    REQUIRE(editor.GetSelectedCameraEntity() == camA);
    const Entity nonCamera = scene.CreateEntity("Plain");
    REQUIRE(editor.SetSelection(nonCamera));
    REQUIRE_FALSE(editor.GetSelectedCameraEntity());
    editor.SetCameraPreviewVisible(false);
    REQUIRE_FALSE(editor.IsCameraPreviewVisible());
}
