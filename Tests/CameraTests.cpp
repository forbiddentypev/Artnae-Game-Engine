#include <Editor/Editor.h>
#include <Editor/ObjectCreationWindow.h>
#include <Runtime/RuntimeComponents.h>
#include <Scene/CameraUtils.h>
#include <Scene/Scene.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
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
