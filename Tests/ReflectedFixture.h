#pragma once

#include <Reflection/Reflection.h>

#include <string>

namespace Artnae::Tests
{
    NENUM(ScriptVisible)
    enum class FixtureMode
    {
        Idle = 0,
        Active = 3,
        Complete = 7
    };

    NSTRUCT(BlueprintType)
    struct FixtureStats
    {
        NPROPERTY(EditAnywhere)
        int Health = 100;

        NPROPERTY(EditAnywhere)
        float Speed = 4.5f;
    };

    class OrdinaryHelper
    {
    public:
        int InternalCounter = 9;
        void Step(float) {}
    };

    class FixtureBase : public Artnae::Reflection::NObject
    {
        NCLASS(Abstract)

    public:
        NFUNCTION()
        int GetBaseTag() const { return m_BaseTag; }

    protected:
        NPROPERTY(EditAnywhere)
        int m_BaseTag = 12;
    };

    class FixtureDerived : public FixtureBase
    {
        NCLASS(Gameplay)

    public:
        NFUNCTION(CallInEditor)
        int AddScore(int delta, float multiplier)
        {
            m_SecretScore += static_cast<int>(static_cast<float>(delta) * multiplier);
            return m_SecretScore;
        }

        NFUNCTION()
        int GetSecretScore() const { return m_SecretScore; }

    private:
        NPROPERTY(EditAnywhere, Category="Scoring")
        int m_SecretScore = 10;

        OrdinaryHelper m_Helper;
    };
}
