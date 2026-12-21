#include <Animation/Animation.h>
#include <Audio/Audio.h>
#include <Physics/Physics.h>
#include <Project/Project.h>
#include <Resources/Resources.h>
#include <Runtime/Runtime.h>
#include <Scene/Scene.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string>

using namespace Artnae;

namespace
{
    struct DemoProject
    {
        std::filesystem::path Root = std::filesystem::temp_directory_path() / ("artnae-runtime-" + AssetId::Generate().ToString());
        DemoProject()
        {
            std::filesystem::copy(ARTNAE_DEMO_PROJECT_DIR, Root,
                std::filesystem::copy_options::recursive);
        }
        ~DemoProject()
        {
            std::error_code ignored;
            std::filesystem::remove_all(Root, ignored);
        }
    };
    AssetId Id(const char* value) { return AssetId::Parse(value).value(); }
}

TEST_CASE("Runtime resources share payloads and release on the last reference")
{
    if (!std::filesystem::is_directory(ARTNAE_DEMO_PROJECT_DIR))
        SKIP("OrbitDemo project fixture is not present in this checkout.");
    DemoProject demo;
    ProjectManager projects;
    std::string error;
    REQUIRE(projects.OpenProject(demo.Root / "Orbit.art", &error));
    auto* project = projects.GetActiveProject();
    ResourceManager resources;
    resources.Initialize(&project->GetAssetRegistry(), demo.Root);
    const auto modelId = Id("00000000-0000-4000-8000-000000000004");
    const auto a = resources.LoadAsset<ModelData>(modelId, &error);
    INFO(error);
    REQUIRE(a);
    const auto b = resources.LoadPath<ModelData>("assets/beacon.gltf", &error);
    REQUIRE(a == b);
    const auto* model = resources.Get<ModelData>(a);
    REQUIRE(model);
    REQUIRE_FALSE(model->SkinnedMeshes.empty());
    REQUIRE(model->Rig.GetBoneCount() > 0);
    REQUIRE_FALSE(model->Animations.empty());
    REQUIRE(resources.Get<AudioData>(a) == nullptr);
    const auto audio = resources.LoadAsset<AudioData>(Id("00000000-0000-4000-8000-000000000006"), &error);
    INFO(error);
    REQUIRE(audio);
    REQUIRE(resources.Get<AudioData>(audio)->IsValid());
    const auto material = resources.LoadAsset<MaterialData>(Id("00000000-0000-4000-8000-000000000002"), &error);
    INFO(error);
    REQUIRE(material);
    REQUIRE(resources.Get<MaterialData>(material)->IsValid());
    REQUIRE(resources.Release(a));
    REQUIRE(resources.IsLoaded(b));
    REQUIRE(resources.Release(b));
    REQUIRE_FALSE(resources.IsLoaded(a));
    REQUIRE(resources.Release(audio));
    REQUIRE(resources.Release(material));
    REQUIRE(resources.GetLoadedCount() == 0);
    REQUIRE_FALSE(resources.LoadAsset<ModelData>(AssetId{}, &error));
    REQUIRE_FALSE(error.empty());
}

TEST_CASE("Animation samples a hierarchy and skins vertices")
{
    Skeleton skeleton;
    REQUIRE(skeleton.AddBone("root", -1) == 0);
    Transform child;
    child.Position = {0, 2, 0};
    REQUIRE(skeleton.AddBone("child", 0, child) == 1);
    AnimationClip clip;
    clip.Duration = 2;
    BoneAnimationChannel channel;
    channel.Bone = 0;
    channel.Positions = {{0, {0,0,0}}, {2, {4,0,0}}};
    clip.Channels.push_back(channel);
    SampledPose pose;
    AnimationSampler::Evaluate(clip, skeleton, 1, false, pose);
    REQUIRE(pose.IsCompatibleWith(skeleton));
    REQUIRE(pose.WorldMatrices[1][3].x == Catch::Approx(2));
    REQUIRE(pose.WorldMatrices[1][3].y == Catch::Approx(2));
    SkinInfluence influence;
    influence.Bones[0] = 1;
    influence.Weights[0] = 1;
    std::vector<Math::Vector3> result;
    SkinPositions({{0,0,0}}, {influence}, skeleton, pose, result);
    REQUIRE(result.size() == 1);
    REQUIRE(result[0].x == Catch::Approx(2));
    REQUIRE(result[0].y == Catch::Approx(2));
}

TEST_CASE("Bullet bodies synchronize transforms and emit filtered contact transitions")
{
    Scene scene;
    auto& registry = scene.GetRegistry();
    const auto floor = scene.CreateEntity("floor");
    registry.Get<Transform>(floor).Position.y = -0.5f;
    auto& ground = registry.Emplace<RigidBodyComponent>(floor);
    ground.HalfExtents = {5, 0.5f, 5};
    ground.Mass = 0;
    const auto ball = scene.CreateEntity("ball");
    registry.Get<Transform>(ball).Position.y = 3;
    auto& body = registry.Emplace<RigidBodyComponent>(ball);
    body.Shape = ColliderShape::Sphere;
    PhysicsWorld physics;
    std::string error;
    REQUIRE(physics.Initialize({0,-9.81f,0}, &error));
    bool contact = false;
    for (int i = 0; i < 240; ++i)
    {
        REQUIRE(physics.Step(scene, 1.0f/60.0f, &error));
        for (const auto& event : physics.GetCollisionEvents()) contact |= event.Began;
    }
    REQUIRE(contact);
    REQUIRE(registry.Get<Transform>(ball).Position.y == Catch::Approx(0.5).margin(0.05));
    REQUIRE(physics.SetLinearVelocity(ball, {0, 5, 0}));
    REQUIRE(physics.Step(scene, 1.0f/60.0f, &error));
    REQUIRE(registry.Get<Transform>(ball).Position.y > 0.5f);
    REQUIRE(scene.DestroyEntity(ball));
    REQUIRE(physics.Step(scene, 1.0f/60.0f, &error));
    Math::Vector3 velocity;
    REQUIRE_FALSE(physics.GetLinearVelocity(ball, velocity));
    physics.Shutdown();
}

TEST_CASE("Runtime scenes round trip and audio sources shut down")
{
    if (!std::filesystem::is_directory(ARTNAE_DEMO_PROJECT_DIR))
        SKIP("OrbitDemo project fixture is not present in this checkout.");
    DemoProject demo;
    RegisterRuntimeComponents();
    Scene scene;
    std::string error;
    std::vector<std::string> warnings;
    REQUIRE(scene.LoadFromFile(demo.Root / "scenes/start.scene", &error, &warnings));
    REQUIRE(warnings.empty());
    REQUIRE(scene.SaveToFile(demo.Root / "scenes/roundtrip.scene", &error));
    Scene loaded;
    REQUIRE(loaded.LoadFromFile(demo.Root / "scenes/roundtrip.scene", &error, &warnings));
    REQUIRE(warnings.empty());
    const auto player = loaded.FindEntityByName("Player");
    REQUIRE(player);
    REQUIRE(loaded.GetRegistry().Has<RigidBodyComponent>(*player));
    auto& source = loaded.GetRegistry().Get<AudioSourceComponent>(*player);
    source.Play();
    ProjectManager projects;
    REQUIRE(projects.OpenProject(demo.Root / "Orbit.art", &error));
    auto* project = projects.GetActiveProject();
    ResourceManager resources;
    resources.Initialize(&project->GetAssetRegistry(), demo.Root);
    AudioSystem audio;
    REQUIRE(audio.Initialize(&error));
    REQUIRE(audio.Update(loaded, resources, &error));
    audio.SetPaused(true);
    audio.SetPaused(false);
    source.Pause();
    REQUIRE(audio.Update(loaded, resources, &error));
    source.Stop();
    REQUIRE(audio.Update(loaded, resources, &error));
    audio.Shutdown();
    REQUIRE(resources.GetLoadedCount() == 0);
    resources.Shutdown();
}
