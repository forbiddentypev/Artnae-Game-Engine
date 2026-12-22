#pragma once

#include "EditorPanel.h"

#include <Particles/Particles.h>

namespace Artnae::Editor
{
    class ParticlePreviewPanel final : public EditorPanel
    {
    public:
        ParticlePreviewPanel() : EditorPanel("Particle Preview") {}
        void Render(PanelContext& context) override;

    private:
        ParticleSystem m_Particles;
        Scene* m_Scene = nullptr;
    };
}
