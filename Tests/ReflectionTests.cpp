#include <Reflection/Reflection.h>
#include <Scripting/Scripting.h>
#include "ReflectedFixture.h"

#include <catch2/catch_test_macros.hpp>

#include <any>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <system_error>

namespace
{
    class TestObject : public Artnae::Reflection::NObject
    {
        NCLASS()

    public:
        NPROPERTY()
        int Level = 1;

        NFUNCTION()
        int AddOne() { return ++Level; }

        NFUNCTION()
        int AddScaled(int delta, int scale) { Level += delta * scale; return Level; }

        NFUNCTION()
        int GetLevelConst() const { return Level; }

        static int DoubleValue(int value) { return value * 2; }
    };

    class OrdinaryObject
    {
    public:
        int Value = 7;
    };

    class TestBase : public Artnae::Reflection::NObject
    {
        NCLASS()

    public:
        int BaseId = 55;
        int ReadBaseId() const { return BaseId; }
    };

    class TestDerived : public TestBase
    {
        NCLASS()

    public:
        float Speed = 2.5f;
    };
}

#ifdef ARTNAE_HAS_GENERATED_REFLECTION
TEST_CASE("ArtnaeHeaderTool generated reflection registers classes, structs, enums, and ordinary members")
{
    auto& registry = Artnae::Reflection::NRegistry::Get();

    const auto* modeEnum = registry.FindEnum("Artnae::Tests::FixtureMode");
    REQUIRE(modeEnum != nullptr);
    REQUIRE(modeEnum->GetMetadata("ScriptVisible") == "true");
    REQUIRE(modeEnum->FindValue("Idle") == 0);
    REQUIRE(modeEnum->FindValue("Active") == 3);
    REQUIRE(modeEnum->FindValue("Complete") == 7);
    REQUIRE(modeEnum->FindName(3) == "Active");

    const auto* statsStruct = registry.FindStruct("Artnae::Tests::FixtureStats");
    REQUIRE(statsStruct != nullptr);
    REQUIRE(statsStruct->GetMetadata("BlueprintType") == "true");
    const auto* hpField = statsStruct->FindField("Health");
    REQUIRE(hpField != nullptr);
    std::any statsValue = Artnae::Tests::FixtureStats{};
    REQUIRE(std::any_cast<int>(hpField->Get(statsValue)) == 100);
    REQUIRE(hpField->Set(statsValue, std::any{250}));
    REQUIRE(std::any_cast<int>(hpField->Get(statsValue)) == 250);

    const auto* baseClass = registry.FindClass("Artnae::Tests::FixtureBase");
    const auto* derivedClass = registry.FindClass("Artnae::Tests::FixtureDerived");
    REQUIRE(baseClass != nullptr);
    REQUIRE(derivedClass != nullptr);
    REQUIRE(derivedClass->IsA(baseClass));
    REQUIRE(derivedClass->GetMetadata("Gameplay") == "true");

    auto instance = derivedClass->CreateInstance();
    REQUIRE(instance != nullptr);
    REQUIRE(instance->GetNClass() == derivedClass);
    REQUIRE(instance->IsKindOf(baseClass));
    REQUIRE(instance->IsA<Artnae::Tests::FixtureBase>());
    REQUIRE(instance->IsKindOf("Artnae::Reflection::NObject"));

    const auto* scoreProp = derivedClass->FindProperty("m_SecretScore");
    REQUIRE(scoreProp != nullptr);
    REQUIRE(scoreProp->GetMetadata("EditAnywhere") == "true");
    REQUIRE(scoreProp->GetMetadata("Category") == "Scoring");
    REQUIRE(std::any_cast<int>(scoreProp->Get(*instance)) == 10);
    REQUIRE(scoreProp->Set(*instance, std::any{20}));
    REQUIRE(std::any_cast<int>(scoreProp->Get(*instance)) == 20);

    const auto* inheritedProp = derivedClass->FindProperty("m_BaseTag");
    REQUIRE(inheritedProp != nullptr);
    REQUIRE(std::any_cast<int>(inheritedProp->Get(*instance)) == 12);

    const auto* addScoreFn = derivedClass->FindFunction("AddScore");
    REQUIRE(addScoreFn != nullptr);
    REQUIRE(addScoreFn->GetParameters().size() == 2);
    REQUIRE(addScoreFn->GetParameters()[0].Name == "delta");
    REQUIRE(addScoreFn->GetParameters()[1].Name == "multiplier");
    REQUIRE(std::any_cast<int>(addScoreFn->Invoke(*instance, {std::any{5}, std::any{2.0f}})) == 30);

    const auto* getScoreFn = derivedClass->FindFunction("GetSecretScore");
    REQUIRE(getScoreFn != nullptr);
    REQUIRE(getScoreFn->IsConst());
    REQUIRE(std::any_cast<int>(getScoreFn->Invoke(*instance)) == 30);

    const auto* helperMember = derivedClass->FindUnreflectedMember("m_Helper");
    REQUIRE(helperMember != nullptr);
    REQUIRE(helperMember->TypeName == "Artnae::Tests::OrdinaryHelper");
}
#endif

TEST_CASE("Reflection registry registers, looks up, and instantiates types with inheritance")
{
    auto& registry = Artnae::Reflection::NRegistry::Get();
    registry.ClearForTests();

    auto* baseDescriptor = registry.RegisterClass<TestBase>("TestBase");
    baseDescriptor->AddProperty(Artnae::Reflection::NProperty::FromMember("BaseId", &TestBase::BaseId));
    baseDescriptor->AddFunction(Artnae::Reflection::NFunction::FromMethod("ReadBaseId", &TestBase::ReadBaseId));

    auto* derivedDescriptor = registry.RegisterClass<TestDerived>("TestDerived", baseDescriptor);
    derivedDescriptor->AddProperty(Artnae::Reflection::NProperty::FromMember("Speed", &TestDerived::Speed));

    REQUIRE(registry.FindClass("TestBase") == baseDescriptor);
    REQUIRE(registry.FindClass<TestDerived>() == derivedDescriptor);
    REQUIRE(registry.FindClass("Missing") == nullptr);
    REQUIRE(derivedDescriptor->IsA(baseDescriptor));

    TestDerived instance;
    REQUIRE(instance.GetNClass() == derivedDescriptor);
    REQUIRE(instance.IsKindOf(baseDescriptor));
    REQUIRE(instance.IsA<TestBase>());
    REQUIRE(derivedDescriptor->FindProperty("BaseId") != nullptr);
    REQUIRE(derivedDescriptor->FindFunction("ReadBaseId") != nullptr);
    REQUIRE(std::any_cast<int>(derivedDescriptor->FindFunction("ReadBaseId")->Invoke(instance)) == 55);

    auto spawned = derivedDescriptor->CreateInstance();
    REQUIRE(spawned != nullptr);
    REQUIRE(spawned->IsA<TestDerived>());
}

TEST_CASE("Ordinary members remain independent of NObject")
{
    OrdinaryObject ordinary;
    REQUIRE(ordinary.Value == 7);
}

TEST_CASE("NProperty and NFunction provide safe dynamic access and parameter validation")
{
    TestObject object;
    auto& registry = Artnae::Reflection::NRegistry::Get();
    registry.ClearForTests();

    auto* classDescriptor = registry.RegisterClass<TestObject>("TestObject");
    classDescriptor->AddProperty(Artnae::Reflection::NProperty::FromMember("Level", &TestObject::Level));
    classDescriptor->AddFunction(Artnae::Reflection::NFunction::FromMethod("AddOne", &TestObject::AddOne));
    classDescriptor->AddFunction(Artnae::Reflection::NFunction::FromMethod(
        "AddScaled", &TestObject::AddScaled, {"delta", "scale"}));
    classDescriptor->AddFunction(Artnae::Reflection::NFunction::FromMethod("GetLevelConst", &TestObject::GetLevelConst));
    classDescriptor->AddFunction(Artnae::Reflection::NFunction::FromStaticMethod(
        "DoubleValue", &TestObject::DoubleValue, {"value"}));

    const auto* property = classDescriptor->FindProperty("Level");
    REQUIRE(property != nullptr);
    REQUIRE(property->GetTypeName() == "int");
    REQUIRE(std::any_cast<int>(property->Get(object)) == 1);
    REQUIRE(property->Set(object, std::any{42}));
    REQUIRE_FALSE(property->Set(object, std::any{std::string{"bad"}}));
    REQUIRE(std::any_cast<int>(property->Get(object)) == 42);

    const auto* addOne = classDescriptor->FindFunction("AddOne");
    REQUIRE(addOne != nullptr);
    REQUIRE(std::any_cast<int>(addOne->Invoke(object)) == 43);

    const auto* addScaled = classDescriptor->FindFunction("AddScaled");
    REQUIRE(addScaled != nullptr);
    REQUIRE(std::any_cast<int>(addScaled->Invoke(object, {std::any{2}, std::any{5}})) == 53);
    REQUIRE_THROWS_AS(addScaled->Invoke(object, {std::any{2}}), std::invalid_argument);
    REQUIRE_THROWS_AS(addScaled->Invoke(object, {std::any{2}, std::any{2.5f}}), std::invalid_argument);

    const auto* constFn = classDescriptor->FindFunction("GetLevelConst");
    REQUIRE(constFn != nullptr);
    REQUIRE(constFn->IsConst());
    REQUIRE(std::any_cast<int>(constFn->Invoke(object)) == 53);

    const auto* staticFn = classDescriptor->FindFunction("DoubleValue");
    REQUIRE(staticFn != nullptr);
    REQUIRE(staticFn->IsStatic());
    REQUIRE(std::any_cast<int>(staticFn->Invoke(object, {std::any{21}})) == 42);
}

TEST_CASE("BuildSystem parses GCC, Clang, and MSVC compiler diagnostics")
{
    const std::string output =
        "/path/to/GameMode.cpp:42:13: error: 'Missing' was not declared in this scope\n"
        "/path/to/Player.h:15: warning: unused variable\n"
        "C:\\Proj\\Actor.cpp(19,7): error C2065: undeclared identifier\n";

    const auto diagnostics = Artnae::Scripting::BuildSystem::ParseDiagnostics(output);
    REQUIRE(diagnostics.size() == 3);
    REQUIRE(diagnostics[0].Severity == "error");
    REQUIRE(diagnostics[0].File == "/path/to/GameMode.cpp");
    REQUIRE(diagnostics[0].Line == 42);
    REQUIRE(diagnostics[0].Column == 13);

    REQUIRE(diagnostics[1].Severity == "warning");
    REQUIRE(diagnostics[1].File == "/path/to/Player.h");
    REQUIRE(diagnostics[1].Line == 15);
    REQUIRE(diagnostics[1].Column == 1);

    REQUIRE(diagnostics[2].Severity == "error");
    REQUIRE(diagnostics[2].File == "C:\\Proj\\Actor.cpp");
    REQUIRE(diagnostics[2].Line == 19);
    REQUIRE(diagnostics[2].Column == 7);
}

#ifdef ARTNAE_HAS_GENERATED_REFLECTION
TEST_CASE("ArtnaeHeaderTool rejects NCLASS declarations that do not inherit from NObject")
{
    const std::filesystem::path tempDir =
        std::filesystem::temp_directory_path() / "artnae_aht_invalid_tests";
    std::error_code fsError;
    std::filesystem::remove_all(tempDir, fsError);
    std::filesystem::create_directories(tempDir, fsError);

    const std::filesystem::path badHeader = tempDir / "InvalidClass.h";
    {
        std::ofstream out(badHeader, std::ios::trunc);
        out << "#pragma once\n"
            << "#include <Reflection/Reflection.h>\n"
            << "class NotReflectedBase {\n"
            << "    NCLASS()\n"
            << "};\n";
    }

    Artnae::Scripting::BuildSystem buildSystem;
    const auto result = buildSystem.RunHeaderTool(
        ARTNAE_HEADER_TOOL_EXE,
        badHeader,
        tempDir,
        {std::filesystem::path{ARTNAE_SOURCE_DIR} / "Engine" / "Artnae"});

    REQUIRE_FALSE(result.Success);
    REQUIRE_FALSE(result.Diagnostics.empty());
    REQUIRE(result.Diagnostics[0].Severity == "error");
    REQUIRE(result.Diagnostics[0].Line == 3);

    std::filesystem::remove_all(tempDir, fsError);
}
#endif
