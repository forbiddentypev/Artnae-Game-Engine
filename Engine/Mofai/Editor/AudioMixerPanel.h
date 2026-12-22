#pragma once

#include "EditorPanel.h"

namespace Mofai::Editor
{
    class AudioMixerPanel final : public EditorPanel
    {
    public:
        AudioMixerPanel() : EditorPanel("Audio Mixer") {}
        void Render(PanelContext& context) override;
    };
}
