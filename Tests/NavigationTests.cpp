#include <Navigation/Navigation.h>
#include <catch2/catch_test_macros.hpp>
#include <filesystem>

TEST_CASE("Navigation grids find and persist walkable paths", "[navigation]") {
 Artnae::NavigationGrid grid; std::string error;
 REQUIRE(grid.Resize(8,8,1,{-4,0,-4},&error));
 for(unsigned y=0;y<7;++y) REQUIRE(grid.SetWalkable(3,y,false));
 std::vector<Artnae::Math::Vector3> path;
 REQUIRE(grid.FindPath(grid.GetCellCenter(0,0),grid.GetCellCenter(7,0),path,&error));
 REQUIRE(path.size()>8);
 for(std::size_t i=1;i<path.size();++i) REQUIRE(std::abs(std::abs(path[i].x-path[i-1].x)+std::abs(path[i].z-path[i-1].z)-1.0f)<1e-5f);
 const auto file=std::filesystem::temp_directory_path()/"artnae-navigation-test.artnav";
 REQUIRE(grid.SaveToFile(file,&error)); Artnae::NavigationGrid loaded; REQUIRE(loaded.LoadFromFile(file,&error));
 REQUIRE(loaded.GetWidth()==8); REQUIRE_FALSE(loaded.IsWalkable(3,2)); REQUIRE(loaded.IsWalkable(3,7));
 std::filesystem::remove(file);
}

TEST_CASE("Navigation agents serialize and move over a route", "[navigation]") {
 Artnae::NavigationSystem::RegisterSerializers(); Artnae::Scene scene;
 const auto entity=scene.CreateEntity("agent"); auto& registry=scene.GetRegistry();
 registry.Emplace<Artnae::NavigationAgentComponent>(entity,Artnae::NavigationAgentComponent{{2.5f,0,.5f},1,true});
 Artnae::NavigationGrid grid; REQUIRE(grid.Resize(4,2,1,{0,0,0}));
 Artnae::NavigationSystem system; system.Update(scene,grid,.5f);
 REQUIRE(registry.Get<Artnae::Transform>(entity).Position.x>0.0f);
 REQUIRE(registry.Get<Artnae::Transform>(entity).Position.x<1.0f);
 const auto file=std::filesystem::temp_directory_path()/"artnae-navigation-scene-test.scene";
 std::string error; REQUIRE(scene.SaveToFile(file,&error)); Artnae::Scene restored; REQUIRE(restored.LoadFromFile(file,&error));
 bool found=false;restored.GetRegistry().Each<Artnae::NavigationAgentComponent>([&](auto,const auto& a){found=true;REQUIRE(a.Enabled);});REQUIRE(found);
 std::filesystem::remove(file);
}
