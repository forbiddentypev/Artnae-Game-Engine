#pragma once
#include "EditorPanel.h"
#include <Navigation/Navigation.h>
namespace Artnae::Editor {
class NavigationPanel final : public EditorPanel {
public: NavigationPanel():EditorPanel("Navigation"){} void Render(PanelContext&) override;
private: NavigationGrid m_Grid; Math::Vector3 m_Start{},m_Goal{8,0,8}; bool m_HasStart=false,m_HasGoal=false; bool m_PaintWalkable=false; unsigned m_BrushRadius=0;
};
}
