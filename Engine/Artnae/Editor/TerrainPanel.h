#pragma once
#include "EditorPanel.h"
#include <Terrain/TerrainSystem.h>
namespace Artnae::Editor { class TerrainPanel final:public EditorPanel { public: TerrainPanel():EditorPanel("Terrain"){} void Render(PanelContext&) override; private: TerrainHeightfield m_Terrain; unsigned m_Radius=2; float m_Strength=.25f; };
}
