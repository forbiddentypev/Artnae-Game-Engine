#pragma once
#include <filesystem>
#include <string>
#include <vector>
namespace Artnae {
class TerrainHeightfield final {
public:
 [[nodiscard]] bool Resize(unsigned width,unsigned height,float spacing,std::string* error=nullptr);
 [[nodiscard]] unsigned GetWidth() const noexcept{return m_Width;} [[nodiscard]] unsigned GetHeight() const noexcept{return m_Height;}
 [[nodiscard]] float GetSpacing() const noexcept{return m_Spacing;} [[nodiscard]] float Get(unsigned x,unsigned z) const noexcept;
 [[nodiscard]] bool Set(unsigned x,unsigned z,float value) noexcept;
 void ApplyBrush(unsigned x,unsigned z,unsigned radius,float strength);
 [[nodiscard]] bool Save(const std::filesystem::path&,std::string* error=nullptr) const;
 [[nodiscard]] bool Load(const std::filesystem::path&,std::string* error=nullptr);
 [[nodiscard]] bool ExportObj(const std::filesystem::path&,std::string* error=nullptr) const;
private: unsigned m_Width=0,m_Height=0; float m_Spacing=1; std::vector<float> m_Heights;
};
}
