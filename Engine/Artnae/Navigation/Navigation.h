#pragma once
#include <Math/Math.h>
#include <Scene/Scene.h>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>
namespace Artnae {
 struct NavigationAgentComponent { Math::Vector3 Destination{}; float Speed=3.0f; bool Enabled=true; };
 class NavigationGrid final {
 public:
  [[nodiscard]] bool Resize(std::uint32_t,std::uint32_t,float,Math::Vector3,std::string* error=nullptr);
  [[nodiscard]] bool IsInitialized() const noexcept{return m_Width>0&&m_Height>0;}
  [[nodiscard]] std::uint32_t GetWidth() const noexcept{return m_Width;} [[nodiscard]] std::uint32_t GetHeight() const noexcept{return m_Height;}
  [[nodiscard]] float GetCellSize() const noexcept{return m_CellSize;} [[nodiscard]] Math::Vector3 GetOrigin() const noexcept{return m_Origin;}
  [[nodiscard]] bool IsWalkable(std::uint32_t,std::uint32_t) const noexcept; [[nodiscard]] bool SetWalkable(std::uint32_t,std::uint32_t,bool) noexcept;
  [[nodiscard]] Math::Vector3 GetCellCenter(std::uint32_t,std::uint32_t) const noexcept;
  [[nodiscard]] bool FindPath(Math::Vector3,Math::Vector3,std::vector<Math::Vector3>&,std::string* error=nullptr) const;
  [[nodiscard]] bool SaveToFile(const std::filesystem::path&,std::string* error=nullptr) const; [[nodiscard]] bool LoadFromFile(const std::filesystem::path&,std::string* error=nullptr);
 private:
  [[nodiscard]] bool ToCell(Math::Vector3,std::uint32_t&,std::uint32_t&) const noexcept;
  std::uint32_t m_Width=0,m_Height=0; float m_CellSize=1; Math::Vector3 m_Origin{}; std::vector<std::uint8_t> m_Walkable;
 };
 class NavigationSystem final { public: static void RegisterSerializers(); void Update(Scene&,const NavigationGrid&,float) const; };
}
