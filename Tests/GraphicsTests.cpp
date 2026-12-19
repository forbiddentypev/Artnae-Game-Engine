#include <Editor/Editor.h>
#include <Renderer/Renderer.h>
#include <Scene/Scene.h>
#include <UI/UI.h>
#include <Window/Window.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <glad/gl.h>
#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

TEST_CASE("OpenGL device loads material assets, draws, and releases resource dependencies")
{
    const char* display = std::getenv("DISPLAY");
    const char* waylandDisplay = std::getenv("WAYLAND_DISPLAY");
    const bool requireGraphics = std::getenv("ARTNAE_REQUIRE_GRAPHICS_TEST") != nullptr;
    if (!requireGraphics && (!display || !*display) && (!waylandDisplay || !*waylandDisplay))
        SKIP("No desktop display is available for the OpenGL resource smoke test.");

    Artnae::Window window;
    std::string error;
    if (!window.Create(Artnae::WindowProperties{
        .Title = "Artnae Graphics Test",
        .Width = 128,
        .Height = 128,
        .Resizable = false,
        .OpenGL = true
    }, &error)) {
        if (requireGraphics)
            FAIL("Could not create the test window: " + error);
        SKIP("Could not open a usable desktop display: " + error);
    }

    Artnae::Renderer renderer;
    REQUIRE(renderer.Create(window, &error));
    Artnae::UI::ImGuiLayer ui;
    REQUIRE(ui.Initialize(window, {}, &error));
    REQUIRE(ui.IsInitialized());
    Artnae::Scene scene;
    const auto sceneEntity = scene.CreateEntity();
    REQUIRE(scene.GetRegistry().IsAlive(sceneEntity));
    Artnae::Editor::Editor editor;
    editor.SetActiveScene(&scene);
    const std::filesystem::path projectDir =
        std::filesystem::temp_directory_path() / "artnae_graphics_project_tests";
    std::error_code projectError;
    std::filesystem::remove_all(projectDir, projectError);
    std::filesystem::create_directories(projectDir, projectError);
    REQUIRE(editor.CreateProject(projectDir, "Graphics Smoke Project", &error));
    REQUIRE(editor.GetActiveProject() != nullptr);
    REQUIRE(editor.GetAssetRegistry() != nullptr);
    editor.ShowProjectHub(true);
    REQUIRE(editor.IsProjectHubVisible());
    editor.GetProjectHub().SetCreateName("Graphics Hub Preview");
    {
        std::ofstream assetOut(projectDir / "assets/smoke.txt", std::ios::binary);
        assetOut << "smoke";
    }
    REQUIRE(editor.GetAssetRegistry()->Scan(&error));
    REQUIRE(editor.GetAssetRegistry()->Save(&error));
    REQUIRE(editor.SetPanelVisible("Viewport", false));
    REQUIRE(editor.SetPanelVisible("Viewport", true));
    REQUIRE_FALSE(editor.SetPanelVisible("Unknown Panel", true));

    constexpr Artnae::RenderColor white{1.0f, 1.0f, 1.0f, 1.0f};
    constexpr std::array<Artnae::RenderVertex, 3> vertices = {{
        {{-0.7f, -0.7f, 0.0f}, white, {0.0f, 0.0f}},
        {{ 0.7f, -0.7f, 0.0f}, white, {1.0f, 0.0f}},
        {{ 0.0f,  0.7f, 0.0f}, white, {0.5f, 1.0f}}
    }};
    constexpr std::array<std::uint32_t, 3> indices{0, 1, 2};
    Artnae::MeshHandle mesh;
    REQUIRE(renderer.CreateMesh(vertices, indices, mesh, &error));

    const std::filesystem::path assets{ARTNAE_TEST_ASSET_DIR};
    Artnae::MaterialHandle fileMaterial;
    REQUIRE(renderer.CreateMaterialFromFile(assets / "materials/checker.artmat", fileMaterial, &error));

    Artnae::ShaderHandle shader;
    REQUIRE(renderer.CreateShaderFromFiles(
        assets / "shaders/mesh.vert", assets / "shaders/mesh.frag", shader, &error));
    Artnae::TextureHandle texture;
    REQUIRE(renderer.CreateTextureFromFile(assets / "textures/checker.ppm", texture, &error));
    Artnae::MaterialHandle sharedMaterial;
    REQUIRE(renderer.CreateMaterial(
        Artnae::MaterialDescription{shader, white, texture}, sharedMaterial, &error));

    REQUIRE_FALSE(renderer.DestroyShader(shader, &error));
    REQUIRE_FALSE(renderer.DestroyTexture(texture, &error));
    REQUIRE(renderer.BeginFrame({0.02f, 0.03f, 0.05f, 1.0f}));
    REQUIRE(renderer.DrawMesh(mesh, fileMaterial, Artnae::Math::Matrix4{1.0f},
        Artnae::Math::Matrix4{1.0f}, Artnae::Math::Matrix4{1.0f}));
    REQUIRE(renderer.DrawMesh(mesh, sharedMaterial, Artnae::Math::Matrix4{1.0f},
        Artnae::Math::Matrix4{1.0f}, Artnae::Math::Matrix4{1.0f}));
    REQUIRE(ui.BeginFrame());
    editor.PrepareFrame(ui);
    ImGui::Begin("UI smoke test");
    ImGui::TextUnformatted("Artnae UI is rendering through ImGui.");
    ImGui::End();
    editor.Render(ui);
    REQUIRE(ui.EndFrame());
    REQUIRE(renderer.EndFrame());
    editor.ShowProjectHub(false);

    // CodeEditorPanel multi-file, duplicate-open, save, unsaved-warning, and ImGui render verification
    const std::filesystem::path codeTestDir =
        std::filesystem::temp_directory_path() / "artnae_code_editor_tests";
    std::error_code fsError;
    std::filesystem::remove_all(codeTestDir, fsError);
    std::filesystem::create_directories(codeTestDir, fsError);

    const std::filesystem::path headerPath = codeTestDir / "Player.h";
    const std::filesystem::path sourcePath = codeTestDir / "Player.cpp";
    {
        std::ofstream hOut(headerPath, std::ios::binary);
        hOut << "#pragma once\nclass Player { public: void Move(float dt); };\n";
        std::ofstream cOut(sourcePath, std::ios::binary);
        cOut << "#include \"Player.h\"\nvoid Player::Move(float dt) {}\n";
    }

    auto& codeEditor = editor.GetCodeEditorPanel();
    REQUIRE_FALSE(codeEditor.OpenSource(codeTestDir / "Missing.cpp"));
    REQUIRE_FALSE(codeEditor.OpenSource(assets / "materials/checker.artmat", &error));
    REQUIRE_FALSE(error.empty());

    REQUIRE(codeEditor.OpenSource(headerPath, &error));
    REQUIRE(error.empty());
    REQUIRE(codeEditor.OpenSource(sourcePath, &error));
    REQUIRE(codeEditor.GetOpenDocumentCount() == 2);

    // Re-opening an already open file must activate it rather than creating a duplicate.
    REQUIRE(codeEditor.OpenSource(headerPath, &error));
    REQUIRE(codeEditor.GetOpenDocumentCount() == 2);
    REQUIRE(codeEditor.GetActivePath() == std::filesystem::weakly_canonical(headerPath));

    auto* doc = codeEditor.GetDocument(headerPath);
    REQUIRE(doc != nullptr);
    const std::string updatedHeader = "#pragma once\nclass Player {\npublic:\n    void Move(float dt);\n};\n";
    doc->EditBuffer.assign(updatedHeader.begin(), updatedHeader.end());
    doc->EditBuffer.push_back('\0');
    doc->EditBuffer.resize(4096, '\0');

    // Render with active open code editor windows (including dockable C++ syntax view)
    REQUIRE(renderer.BeginFrame({0.02f, 0.03f, 0.05f, 1.0f}));
    REQUIRE(ui.BeginFrame());
    editor.PrepareFrame(ui);
    editor.Render(ui);
    REQUIRE(ui.EndFrame());
    REQUIRE(renderer.EndFrame());

    REQUIRE(doc->Unsaved);
    REQUIRE_FALSE(codeEditor.CloseDocument(headerPath, false, &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE(codeEditor.GetOpenDocumentCount() == 2);

    REQUIRE(codeEditor.SaveDocument(headerPath, &error));
    REQUIRE_FALSE(doc->Unsaved);
    {
        std::ifstream verifyStream(headerPath, std::ios::binary);
        std::string diskContents((std::istreambuf_iterator<char>(verifyStream)), std::istreambuf_iterator<char>());
        REQUIRE(diskContents == updatedHeader);
    }

    REQUIRE(codeEditor.OpenAtLocation(sourcePath, 2, 6, &error));
    auto* cppDoc = codeEditor.GetDocument(sourcePath);
    REQUIRE(cppDoc != nullptr);
    REQUIRE(cppDoc->PendingGotoLine == 2);
    REQUIRE(cppDoc->PendingGotoColumn == 6);

    REQUIRE(codeEditor.CloseDocument(headerPath, false, &error));
    REQUIRE(codeEditor.CloseDocument(sourcePath, true, &error));
    REQUIRE(codeEditor.GetOpenDocumentCount() == 0);
    std::filesystem::remove_all(codeTestDir, fsError);
    std::filesystem::remove_all(projectDir, fsError);

    renderer.DestroyMaterial(fileMaterial);
    renderer.DestroyMaterial(sharedMaterial);
    REQUIRE(renderer.DestroyShader(shader, &error));
    REQUIRE(renderer.DestroyTexture(texture, &error));
    renderer.DestroyMesh(mesh);
    ui.Shutdown();
    REQUIRE_FALSE(ui.IsInitialized());
}

TEST_CASE("Renderer draw state restores GL state and mesh bounds are authoritative")
{
    const char* display = std::getenv("DISPLAY");
    const char* waylandDisplay = std::getenv("WAYLAND_DISPLAY");
    const bool requireGraphics = std::getenv("ARTNAE_REQUIRE_GRAPHICS_TEST") != nullptr;
    if (!requireGraphics && (!display || !*display) && (!waylandDisplay || !*waylandDisplay))
        SKIP("No desktop display is available for the draw state graphics test.");

    Artnae::Window window;
    std::string error;
    if (!window.Create(Artnae::WindowProperties{
        .Title = "Artnae Draw State Test",
        .Width = 64,
        .Height = 64,
        .Resizable = false,
        .OpenGL = true
    }, &error)) {
        if (requireGraphics)
            FAIL("Could not create the draw state test window: " + error);
        SKIP("Could not open a usable desktop display: " + error);
    }

    {
        Artnae::Renderer uninitialized;
        Artnae::MeshBounds untouched{{7.0f, 8.0f, 9.0f}, {10.0f, 11.0f, 12.0f}};
        REQUIRE_FALSE(uninitialized.GetMeshBounds(Artnae::MeshHandle{}, untouched));
        REQUIRE(untouched.Min.x == 7.0f);
        REQUIRE(untouched.Min.y == 8.0f);
        REQUIRE(untouched.Min.z == 9.0f);
        REQUIRE(untouched.Max.x == 10.0f);
        REQUIRE(untouched.Max.y == 11.0f);
        REQUIRE(untouched.Max.z == 12.0f);
    }

    Artnae::Renderer renderer;
    REQUIRE(renderer.Create(window, &error));
    constexpr Artnae::RenderColor white{1.0f, 1.0f, 1.0f, 1.0f};

    constexpr std::array<Artnae::RenderVertex, 4> boundsVertices = {{
        {{-2.5f, 1.0f, 0.25f}, white, {0.0f, 0.0f}},
        {{ 3.0f, -4.0f, 2.0f}, white, {0.0f, 0.0f}},
        {{ 0.5f, 2.5f, -1.5f}, white, {0.0f, 0.0f}},
        {{ 1.25f, -0.5f, 0.75f}, white, {0.0f, 0.0f}}
    }};
    constexpr std::array<std::uint32_t, 6> boundsIndices{0, 1, 2, 0, 2, 3};
    Artnae::MeshHandle boundsMesh;
    REQUIRE(renderer.CreateMesh(boundsVertices, boundsIndices, boundsMesh, &error));
    Artnae::MeshBounds bounds;
    REQUIRE(renderer.GetMeshBounds(boundsMesh, bounds));
    REQUIRE(bounds.Min.x == Catch::Approx(-2.5f));
    REQUIRE(bounds.Min.y == Catch::Approx(-4.0f));
    REQUIRE(bounds.Min.z == Catch::Approx(-1.5f));
    REQUIRE(bounds.Max.x == Catch::Approx(3.0f));
    REQUIRE(bounds.Max.y == Catch::Approx(2.5f));
    REQUIRE(bounds.Max.z == Catch::Approx(2.0f));

    Artnae::MeshBounds untouched{{9.0f, 9.0f, 9.0f}, {10.0f, 10.0f, 10.0f}};
    REQUIRE_FALSE(renderer.GetMeshBounds(Artnae::MeshHandle{}, untouched));
    REQUIRE(untouched.Min.x == 9.0f);
    REQUIRE(untouched.Min.y == 9.0f);
    REQUIRE(untouched.Min.z == 9.0f);
    REQUIRE(untouched.Max.x == 10.0f);
    REQUIRE(untouched.Max.y == 10.0f);
    REQUIRE(untouched.Max.z == 10.0f);

    renderer.DestroyMesh(boundsMesh);
    Artnae::MeshBounds stale{{9.0f, 9.0f, 9.0f}, {10.0f, 10.0f, 10.0f}};
    REQUIRE_FALSE(renderer.GetMeshBounds(boundsMesh, stale));
    REQUIRE(stale.Min.x == 9.0f);
    REQUIRE(stale.Min.y == 9.0f);
    REQUIRE(stale.Min.z == 9.0f);
    REQUIRE(stale.Max.x == 10.0f);
    REQUIRE(stale.Max.y == 10.0f);
    REQUIRE(stale.Max.z == 10.0f);

    constexpr std::array<Artnae::RenderVertex, 3> screenVertices = {{
        {{-1.0f, -1.0f, 0.0f}, white, {0.0f, 0.0f}},
        {{ 3.0f, -1.0f, 0.0f}, white, {2.0f, 0.0f}},
        {{-1.0f,  3.0f, 0.0f}, white, {0.0f, 2.0f}}
    }};
    constexpr std::array<std::uint32_t, 3> screenIndices{0, 1, 2};
    Artnae::MeshHandle screenMesh;
    REQUIRE(renderer.CreateMesh(screenVertices, screenIndices, screenMesh, &error));

    const std::filesystem::path assets{ARTNAE_TEST_ASSET_DIR};
    Artnae::ShaderHandle shader;
    REQUIRE(renderer.CreateShaderFromFiles(assets / "shaders/mesh.vert", assets / "shaders/mesh.frag", shader, &error));
    Artnae::MaterialHandle redMaterial;
    REQUIRE(renderer.CreateMaterial(
        Artnae::MaterialDescription{shader, Artnae::RenderColor{1.0f, 0.0f, 0.0f, 1.0f}, {}},
        redMaterial, &error));
    Artnae::MaterialHandle greenMaterial;
    REQUIRE(renderer.CreateMaterial(
        Artnae::MaterialDescription{shader, Artnae::RenderColor{0.0f, 1.0f, 0.0f, 1.0f}, {}},
        greenMaterial, &error));

    Artnae::RenderTargetHandle target;
    REQUIRE(renderer.CreateRenderTarget(16, 16, target, &error));
    const Artnae::Math::Matrix4 identity{1.0f};
    const auto nearModel = glm::translate(identity, Artnae::Math::Vector3{0.0f, 0.0f, -0.5f});
    const auto farModel = glm::translate(identity, Artnae::Math::Vector3{0.0f, 0.0f, 0.5f});
    const Artnae::DrawState customState{
        .DepthTest = false,
        .DepthWrite = false,
        .Blend = true,
        .CullBackFace = true,
        .PolygonOffset = true,
        .PolygonOffsetFactor = -1.0f,
        .PolygonOffsetUnits = -1.0f
    };

    REQUIRE(renderer.BeginRenderTarget(target, {0.0f, 0.0f, 1.0f, 1.0f}));
    REQUIRE(renderer.DrawMesh(screenMesh, redMaterial, identity, identity, identity));
    REQUIRE(renderer.DrawMesh(screenMesh, redMaterial, identity, identity, identity, customState));

    REQUIRE(glIsEnabled(GL_DEPTH_TEST) == GL_TRUE);
    GLboolean depthWrite = GL_FALSE;
    glGetBooleanv(GL_DEPTH_WRITEMASK, &depthWrite);
    REQUIRE(depthWrite == GL_TRUE);
    REQUIRE(glIsEnabled(GL_BLEND) == GL_FALSE);
    REQUIRE(glIsEnabled(GL_CULL_FACE) == GL_FALSE);
    REQUIRE(glIsEnabled(GL_POLYGON_OFFSET_FILL) == GL_FALSE);
    REQUIRE(glGetError() == GL_NO_ERROR);
    REQUIRE(renderer.EndRenderTarget());

    REQUIRE(renderer.BeginRenderTarget(target, {0.0f, 0.0f, 1.0f, 1.0f}));
    REQUIRE(renderer.DrawMesh(screenMesh, redMaterial, nearModel, identity, identity));
    REQUIRE(renderer.DrawMesh(screenMesh, greenMaterial, farModel, identity, identity));
    std::array<unsigned char, 4> pixel{};
    glReadPixels(8, 8, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
    REQUIRE(glGetError() == GL_NO_ERROR);
    REQUIRE(pixel[0] > 250);
    REQUIRE(pixel[1] < 5);
    REQUIRE(pixel[2] < 5);
    REQUIRE(pixel[3] > 250);
    REQUIRE(renderer.EndRenderTarget());

    renderer.DestroyRenderTarget(target);
    renderer.DestroyMaterial(redMaterial);
    renderer.DestroyMaterial(greenMaterial);
    REQUIRE(renderer.DestroyShader(shader, &error));
    renderer.DestroyMesh(screenMesh);
    renderer.Destroy();
}

TEST_CASE("Renderer::DrawScene draws visible meshes with world hierarchy and skips hidden or invalid entries")
{
    const char* display = std::getenv("DISPLAY");
    const char* waylandDisplay = std::getenv("WAYLAND_DISPLAY");
    const bool requireGraphics = std::getenv("ARTNAE_REQUIRE_GRAPHICS_TEST") != nullptr;
    if (!requireGraphics && (!display || !*display) && (!waylandDisplay || !*waylandDisplay))
        SKIP("No desktop display is available for the scene draw graphics test.");

    Artnae::Window window;
    std::string error;
    if (!window.Create(Artnae::WindowProperties{
        .Title = "Artnae Scene Draw Test",
        .Width = 64,
        .Height = 64,
        .Resizable = false,
        .OpenGL = true
    }, &error)) {
        if (requireGraphics)
            FAIL("Could not create the scene draw test window: " + error);
        SKIP("Could not open a usable display: " + error);
    }

    Artnae::Renderer renderer;
    REQUIRE(renderer.Create(window, &error));
    constexpr Artnae::RenderColor white{1.0f, 1.0f, 1.0f, 1.0f};

    constexpr std::array<Artnae::RenderVertex, 4> quadVertices = {{
        {{-0.1f, -0.1f, 0.0f}, white, {0.0f, 0.0f}},
        {{ 0.1f, -0.1f, 0.0f}, white, {1.0f, 0.0f}},
        {{ 0.1f,  0.1f, 0.0f}, white, {1.0f, 1.0f}},
        {{-0.1f,  0.1f, 0.0f}, white, {0.0f, 1.0f}}
    }};
    constexpr std::array<std::uint32_t, 6> quadIndices{0, 1, 2, 0, 2, 3};
    Artnae::MeshHandle mesh;
    REQUIRE(renderer.CreateMesh(quadVertices, quadIndices, mesh, &error));

    const std::filesystem::path assets{ARTNAE_TEST_ASSET_DIR};
    Artnae::ShaderHandle shader;
    REQUIRE(renderer.CreateShaderFromFiles(
        assets / "shaders/mesh.vert", assets / "shaders/mesh.frag", shader, &error));
    Artnae::MaterialHandle redMaterial;
    REQUIRE(renderer.CreateMaterial(
        Artnae::MaterialDescription{shader, Artnae::RenderColor{1.0f, 0.0f, 0.0f, 1.0f}, {}},
        redMaterial, &error));
    Artnae::MaterialHandle greenMaterial;
    REQUIRE(renderer.CreateMaterial(
        Artnae::MaterialDescription{shader, Artnae::RenderColor{0.0f, 1.0f, 0.0f, 1.0f}, {}},
        greenMaterial, &error));

    Artnae::RenderTargetHandle target;
    REQUIRE(renderer.CreateRenderTarget(64, 64, target, &error));

    Artnae::Scene scene;
    const auto parent = scene.CreateEntity();
    scene.GetRegistry().Get<Artnae::Transform>(parent).Position = {0.5f, 0.0f, 0.0f};
    const auto child = scene.CreateEntity();
    scene.GetRegistry().Get<Artnae::Transform>(child).Position = {0.0f, 0.5f, 0.0f};
    auto& childRenderer = scene.GetRegistry().Emplace<Artnae::MeshRenderer>(child);
    childRenderer.Mesh = mesh;
    childRenderer.Material = redMaterial;
    REQUIRE(scene.SetParent(child, parent));

    const auto hidden = scene.CreateEntity();
    auto& hiddenRenderer = scene.GetRegistry().Emplace<Artnae::MeshRenderer>(hidden);
    hiddenRenderer.Mesh = mesh;
    hiddenRenderer.Material = greenMaterial;
    hiddenRenderer.Visible = false;

    const auto invalidMesh = scene.CreateEntity();
    auto& invalidMeshRenderer = scene.GetRegistry().Emplace<Artnae::MeshRenderer>(invalidMesh);
    invalidMeshRenderer.Mesh = Artnae::MeshHandle{999999};
    invalidMeshRenderer.Material = redMaterial;

    const auto invalidMaterial = scene.CreateEntity();
    auto& invalidMaterialRenderer = scene.GetRegistry().Emplace<Artnae::MeshRenderer>(invalidMaterial);
    invalidMaterialRenderer.Mesh = mesh;
    invalidMaterialRenderer.Material = Artnae::MaterialHandle{999999};

    const Artnae::Math::Matrix4 identity{1.0f};
    REQUIRE(renderer.BeginRenderTarget(target, {0.0f, 0.0f, 1.0f, 1.0f}));
    REQUIRE(renderer.DrawScene(scene, identity, identity) == 1);

    const auto readPixel = [](int x, int y) {
        std::array<unsigned char, 4> pixel{};
        glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
        return pixel;
    };
    const auto isRed = [](const std::array<unsigned char, 4>& pixel) {
        return pixel[0] > 250 && pixel[1] < 5 && pixel[2] < 5 && pixel[3] > 250;
    };
    const auto isBlue = [](const std::array<unsigned char, 4>& pixel) {
        return pixel[0] < 5 && pixel[1] < 5 && pixel[2] > 250 && pixel[3] > 250;
    };

    REQUIRE(isRed(readPixel(48, 48)));
    REQUIRE(isBlue(readPixel(32, 32)));
    REQUIRE(isBlue(readPixel(32, 48)));
    REQUIRE(isBlue(readPixel(48, 32)));
    REQUIRE(glGetError() == GL_NO_ERROR);
    REQUIRE(renderer.EndRenderTarget());

    renderer.DestroyRenderTarget(target);
    renderer.DestroyMaterial(redMaterial);
    renderer.DestroyMaterial(greenMaterial);
    REQUIRE(renderer.DestroyShader(shader, &error));
    renderer.DestroyMesh(mesh);
    renderer.Destroy();
}
