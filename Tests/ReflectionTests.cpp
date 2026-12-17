#include <Reflection/Reflection.h>

#include <catch2/catch_test_macros.hpp>

#include <any>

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
    };

    class OrdinaryObject
    {
    public:
        int Value = 7;
    };

    class TestBase : public Artnae::Reflection::NObject
    {
        NCLASS()
    };

    class TestDerived : public TestBase
    {
        NCLASS()
    };
}

TEST_CASE("Reflection registry registers and looks up types")
{
    auto& registry = Artnae::Reflection::NRegistry::Get();
    registry.ClearForTests();

    auto base = std::make_unique<Artnae::Reflection::NClass>("TestBase");
    auto* baseDescriptor = registry.RegisterClass(std::move(base));
    auto derived = std::make_unique<Artnae::Reflection::NClass>("TestDerived", baseDescriptor);
    (void)registry.RegisterClass(std::move(derived));

    REQUIRE(registry.FindClass("TestBase") == baseDescriptor);
    REQUIRE(registry.FindClass("Missing") == nullptr);
    REQUIRE(registry.FindClass("TestDerived") != nullptr);
    REQUIRE(registry.FindClass("TestDerived")->IsA(baseDescriptor));
}

TEST_CASE("Ordinary members do not become reflected objects")
{
    OrdinaryObject ordinary;
    REQUIRE(ordinary.Value == 7);
}

TEST_CASE("NProperty and NFunction provide safe dynamic access")
{
    TestObject object;
    auto& registry = Artnae::Reflection::NRegistry::Get();
    registry.ClearForTests();

    auto descriptor = std::make_unique<Artnae::Reflection::NClass>("TestObject");
    descriptor->AddProperty(Artnae::Reflection::NProperty::FromMember("Level", &TestObject::Level));
    descriptor->AddFunction(Artnae::Reflection::NFunction::FromMethod("AddOne", &TestObject::AddOne));
    (void)registry.RegisterClass(std::move(descriptor));

    auto* classDescriptor = registry.FindClass("TestObject");
    REQUIRE(classDescriptor != nullptr);
    const auto* property = classDescriptor->FindProperty("Level");
    REQUIRE(property != nullptr);
    REQUIRE(std::any_cast<int>(property->Get(object)) == 1);
    REQUIRE(property->Set(object, std::any{42}));
    REQUIRE(std::any_cast<int>(property->Get(object)) == 42);

    const auto* function = classDescriptor->FindFunction("AddOne");
    REQUIRE(function != nullptr);
    REQUIRE(std::any_cast<int>(function->Invoke(object)) == 43);
}
