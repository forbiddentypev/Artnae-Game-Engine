#include <Animation/Animation.h>
#include <Audio/Audio.h>
#include <Physics/Physics.h>
#include <Project/Project.h>
#include <Resources/Resources.h>
#include <Runtime/Runtime.h>
#include <Scene/Scene.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <limits>
#include <sstream>
#include <string>

using namespace Mofai;

namespace
{
    struct DemoProject
    {
        std::filesystem::path Root = std::filesystem::temp_directory_path() / ("mofai-runtime-" + AssetId::Generate().ToString());
        DemoProject()
        {
            std::filesystem::copy(MF_DEMO_PROJECT_DIR, Root,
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
    if (!std::filesystem::is_directory(MF_DEMO_PROJECT_DIR))
        SKIP("OrbitDemo project fixture is not present in this checkout.");
    DemoProject demo;
    ProjectManager projects;
    std::string error;
    REQUIRE(projects.OpenProject(demo.Root / "Orbit.mofai", &error));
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
    bool checkedContact = false;
    for (int i = 0; i < 240; ++i)
    {
        REQUIRE(physics.Step(scene, 1.0f/60.0f, &error));
        for (const auto& event : physics.GetCollisionEvents())
        {
            contact |= event.Began;
            if (event.Began && !checkedContact)
            {
                checkedContact = true;
                const float normalLength = std::sqrt(
                    event.Normal.x * event.Normal.x + event.Normal.y * event.Normal.y +
                    event.Normal.z * event.Normal.z);
                REQUIRE(normalLength == Catch::Approx(1.0f).margin(0.02f));
                REQUIRE(std::abs(event.Normal.y) == Catch::Approx(1.0f).margin(0.05f));
                // The normal points from First toward Second, with First the lower entity key.
                if (event.First == floor)
                    REQUIRE(event.Normal.y > 0.9f);
                else
                {
                    REQUIRE(event.First == ball);
                    REQUIRE(event.Normal.y < -0.9f);
                }
                REQUIRE(event.Point.y == Catch::Approx(0.0f).margin(0.1f));
                REQUIRE(event.Point.x == Catch::Approx(0.0f).margin(0.1f));
                REQUIRE(event.Point.z == Catch::Approx(0.0f).margin(0.1f));
            }
        }
    }
    REQUIRE(contact);
    REQUIRE(checkedContact);
    REQUIRE(physics.GetBodyCount() == 2);
    REQUIRE(registry.Get<Transform>(ball).Position.y == Catch::Approx(0.5).margin(0.05));
    REQUIRE(physics.SetLinearVelocity(ball, {0, 5, 0}));
    REQUIRE(physics.Step(scene, 1.0f/60.0f, &error));
    REQUIRE(registry.Get<Transform>(ball).Position.y > 0.5f);
    REQUIRE(scene.DestroyEntity(ball));
    REQUIRE(physics.Step(scene, 1.0f/60.0f, &error));
    REQUIRE(physics.GetBodyCount() == 1);
    Math::Vector3 velocity;
    REQUIRE_FALSE(physics.GetLinearVelocity(ball, velocity));
    physics.Shutdown();
}

TEST_CASE("Rigid body restitution damping and axis constraints affect simulation")
{
    std::string error;
    {
        Scene scene;
        auto& registry = scene.GetRegistry();
        const auto floor = scene.CreateEntity("bouncy-floor");
        registry.Get<Transform>(floor).Position.y = -0.5f;
        auto& ground = registry.Emplace<RigidBodyComponent>(floor);
        ground.HalfExtents = {10.0f, 0.5f, 10.0f};
        ground.Mass = 0.0f;
        const auto ball = scene.CreateEntity("bouncy-ball");
        registry.Get<Transform>(ball).Position.y = 3.0f;
        auto& body = registry.Emplace<RigidBodyComponent>(ball);
        body.Shape = ColliderShape::Sphere;
        body.Restitution = 0.9f;
        PhysicsWorld physics;
        REQUIRE(physics.Initialize({0.0f, -9.81f, 0.0f}, &error));
        bool contacted = false;
        float highestAfterContact = 0.0f;
        for (int i = 0; i < 300; ++i)
        {
            REQUIRE(physics.Step(scene, 1.0f / 60.0f, &error));
            for (const auto& event : physics.GetCollisionEvents())
                if (event.Began && ((event.First == ball) || (event.Second == ball)))
                    contacted = true;
            if (contacted)
                highestAfterContact = std::max(
                    highestAfterContact, registry.Get<Transform>(ball).Position.y);
        }
        REQUIRE(contacted);
        // With restitution 0.9 the ball rebounds well above its resting height of 0.5.
        REQUIRE(highestAfterContact > 1.5f);
        physics.Shutdown();
    }
    {
        Scene scene;
        auto& registry = scene.GetRegistry();
        const auto damped = scene.CreateEntity("damped");
        const auto free = scene.CreateEntity("free");
        const auto locked = scene.CreateEntity("locked");
        registry.Get<Transform>(damped).Position = {0.0f, 0.0f, 0.0f};
        registry.Get<Transform>(free).Position = {0.0f, 20.0f, 0.0f};
        registry.Get<Transform>(locked).Position = {0.0f, -20.0f, 0.0f};
        auto& dampedBody = registry.Emplace<RigidBodyComponent>(damped);
        dampedBody.Shape = ColliderShape::Sphere;
        dampedBody.LinearDamping = 0.5f;
        dampedBody.AngularDamping = 0.5f;
        auto& freeBody = registry.Emplace<RigidBodyComponent>(free);
        freeBody.Shape = ColliderShape::Sphere;
        auto& lockedBody = registry.Emplace<RigidBodyComponent>(locked);
        lockedBody.Shape = ColliderShape::Sphere;
        lockedBody.LinearFactor = {0.0f, 1.0f, 1.0f};
        lockedBody.AngularFactor = {0.0f, 0.0f, 0.0f};

        PhysicsWorld physics;
        REQUIRE(physics.Initialize({0.0f, 0.0f, 0.0f}, &error));
        REQUIRE(physics.Step(scene, 1.0f / 60.0f, &error));
        REQUIRE(physics.GetBodyCount() == 3);
        REQUIRE(physics.SetLinearVelocity(damped, {4.0f, 0.0f, 0.0f}));
        REQUIRE(physics.SetLinearVelocity(free, {4.0f, 0.0f, 0.0f}));
        REQUIRE(physics.SetLinearVelocity(locked, {5.0f, 0.0f, 0.0f}));
        REQUIRE(physics.SetAngularVelocity(damped, {0.0f, 4.0f, 0.0f}));
        REQUIRE(physics.SetAngularVelocity(locked, {0.0f, 5.0f, 0.0f}));
        Math::Vector3 velocity;
        REQUIRE(physics.GetLinearVelocity(damped, velocity));
        REQUIRE(velocity.x == Catch::Approx(4.0f));
        Math::Vector3 angular;
        REQUIRE(physics.GetAngularVelocity(damped, angular));
        REQUIRE(angular.y == Catch::Approx(4.0f));

        for (int i = 0; i < 60; ++i)
            REQUIRE(physics.Step(scene, 1.0f / 60.0f, &error));
        Math::Vector3 dampedVelocity, freeVelocity, dampedAngular;
        REQUIRE(physics.GetLinearVelocity(damped, dampedVelocity));
        REQUIRE(physics.GetLinearVelocity(free, freeVelocity));
        REQUIRE(physics.GetAngularVelocity(damped, dampedAngular));
        REQUIRE(freeVelocity.x == Catch::Approx(4.0f).margin(0.01f));
        REQUIRE(dampedVelocity.x < 2.3f);
        REQUIRE(dampedVelocity.x > 1.5f);
        REQUIRE(dampedAngular.y < 2.3f);
        REQUIRE(dampedAngular.y > 1.5f);
        REQUIRE(registry.Get<Transform>(locked).Position.x == Catch::Approx(0.0f).margin(0.001f));
        const Math::Quaternion lockedRotation = registry.Get<Transform>(locked).Rotation;
        REQUIRE(std::abs(lockedRotation.w) == Catch::Approx(1.0f).margin(0.001f));
        physics.Shutdown();
    }
    {
        RigidBodyComponent invalid;
        invalid.Restitution = -0.1f;
        REQUIRE_FALSE(PhysicsWorld::IsValidRigidBody(invalid));
        invalid.Restitution = 0.5f;
        invalid.LinearDamping = std::numeric_limits<float>::quiet_NaN();
        REQUIRE_FALSE(PhysicsWorld::IsValidRigidBody(invalid));
        invalid.LinearDamping = 0.0f;
        invalid.AngularFactor = {-1.0f, 1.0f, 1.0f};
        REQUIRE_FALSE(PhysicsWorld::IsValidRigidBody(invalid));
    }
}

TEST_CASE("Rigid body settings round trip and legacy payloads keep defaults")
{
    PhysicsWorld::RegisterSerializers();
    Scene scene;
    const Entity entity = scene.CreateEntity("Physics Body");
    auto& body = scene.GetRegistry().Emplace<RigidBodyComponent>(entity);
    body.Shape = ColliderShape::Capsule;
    body.HalfExtents = {1.0f, 2.0f, 3.0f};
    body.Radius = 0.75f;
    body.Height = 2.5f;
    body.Mass = 4.5f;
    body.Friction = 0.8f;
    body.Group = 3;
    body.Mask = 0x00ff;
    body.Kinematic = false;
    body.Restitution = 0.6f;
    body.LinearDamping = 0.2f;
    body.AngularDamping = 0.3f;
    body.LinearFactor = {1.0f, 0.0f, 1.0f};
    body.AngularFactor = {0.0f, 1.0f, 0.0f};

    std::stringstream stream;
    std::string error;
    REQUIRE(scene.Save(stream, &error));
    Scene loaded;
    REQUIRE(loaded.Load(stream, &error));
    REQUIRE(loaded.GetEntities().size() == 1);
    const RigidBodyComponent& restored =
        loaded.GetRegistry().Get<RigidBodyComponent>(loaded.GetEntities().front());
    REQUIRE(restored == body);

    const ComponentSerializer* serializer = FindComponentSerializer("RigidBody");
    REQUIRE(serializer != nullptr);
    Registry registry;
    const Entity legacyEntity = registry.Create();
    ComponentReader reader;
    REQUIRE(reader.Parse(
        "shape=1 extents=0.5,0.5,0.5 radius=0.5 height=1 mass=1 friction=0.5 group=1 mask=65535 kinematic=0",
        error));
    REQUIRE(serializer->Load(registry, legacyEntity, reader, error));
    const RigidBodyComponent& legacy = registry.Get<RigidBodyComponent>(legacyEntity);
    REQUIRE(legacy.Shape == ColliderShape::Sphere);
    REQUIRE(legacy.Restitution == Catch::Approx(0.0f));
    REQUIRE(legacy.LinearDamping == Catch::Approx(0.0f));
    REQUIRE(legacy.AngularDamping == Catch::Approx(0.0f));
    REQUIRE(legacy.LinearFactor == Math::Vector3{1.0f, 1.0f, 1.0f});
    REQUIRE(legacy.AngularFactor == Math::Vector3{1.0f, 1.0f, 1.0f});
}

TEST_CASE("Physics debug wireframes match collider shapes and world transforms")
{
    RigidBodyComponent box;
    box.Shape = ColliderShape::Box;
    box.HalfExtents = {1.0f, 2.0f, 3.0f};
    const auto boxLines = BuildColliderDebugLines(box, Math::Matrix4{1.0f});
    REQUIRE(boxLines.size() == 12);
    for (const auto& line : boxLines)
    {
        for (const Math::Vector3& point : {line.Start, line.End})
        {
            REQUIRE(std::abs(point.x) <= 1.001f);
            REQUIRE(std::abs(point.y) <= 2.001f);
            REQUIRE(std::abs(point.z) <= 3.001f);
        }
    }

    RigidBodyComponent sphere;
    sphere.Shape = ColliderShape::Sphere;
    sphere.Radius = 0.75f;
    REQUIRE(BuildColliderDebugLines(sphere, Math::Matrix4{1.0f}).size() == 72);

    RigidBodyComponent capsule;
    capsule.Shape = ColliderShape::Capsule;
    capsule.Radius = 0.5f;
    capsule.Height = 2.0f;
    REQUIRE(BuildColliderDebugLines(capsule, Math::Matrix4{1.0f}).size() == 100);

    RigidBodyComponent invalid = box;
    invalid.HalfExtents = {0.0f, 1.0f, 1.0f};
    REQUIRE(BuildColliderDebugLines(invalid, Math::Matrix4{1.0f}).empty());

    Scene scene;
    const Entity entity = scene.CreateEntity("Collider");
    scene.GetRegistry().Get<Transform>(entity).Position = {5.0f, 1.0f, -2.0f};
    scene.GetRegistry().Emplace<RigidBodyComponent>(entity, box);
    const auto sceneLines = BuildScenePhysicsDebugLines(scene);
    REQUIRE(sceneLines.size() == 12);
    for (const auto& line : sceneLines)
    {
        for (const Math::Vector3& point : {line.Start, line.End})
        {
            REQUIRE(std::abs(point.x - 5.0f) <= 1.001f);
            REQUIRE(std::abs(point.y - 1.0f) <= 2.001f);
            REQUIRE(std::abs(point.z + 2.0f) <= 3.001f);
        }
    }
}

TEST_CASE("Runtime scenes round trip and audio sources shut down")
{
    if (!std::filesystem::is_directory(MF_DEMO_PROJECT_DIR))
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
    REQUIRE(projects.OpenProject(demo.Root / "Orbit.mofai", &error));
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
