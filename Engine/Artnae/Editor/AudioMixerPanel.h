#pragma once

#include "EditorPanel.h"

namespace Artnae::Editor
{
    class AudioMixerPanel final : public EditorPanel
    {
    public:
        AudioMixerPanel() : EditorPanel("Audio Mixer") {}
        void Render(PanelContext& context) override;
    };
}
