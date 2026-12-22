#include <Terrain/Terrain.h>
#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
TEST_CASE("Terrain brush edits persist and export a mesh", "[terrain]") {
 Artnae::TerrainHeightfield terrain; std::string error;
 REQUIRE(terrain.Resize(8,8,2,&error)); terrain.ApplyBrush(4,4,2,1.0f);
 REQUIRE(terrain.Get(4,4)>0); REQUIRE(terrain.Get(0,0)==0);
 const auto dir=std::filesystem::temp_directory_path();const auto file=dir/"artnae-terrain-test.artterrain";const auto obj=dir/"artnae-terrain-test.obj";
 REQUIRE(terrain.Save(file,&error)); Artnae::TerrainHeightfield loaded; REQUIRE(loaded.Load(file,&error)); REQUIRE(loaded.Get(4,4)==terrain.Get(4,4));
 REQUIRE(loaded.ExportObj(obj,&error)); std::ifstream mesh(obj);std::string text((std::istreambuf_iterator<char>(mesh)),{});REQUIRE(text.find("v 8 ")!=std::string::npos);REQUIRE(text.find("f ")!=std::string::npos);
 std::filesystem::remove(file);std::filesystem::remove(obj);
}
