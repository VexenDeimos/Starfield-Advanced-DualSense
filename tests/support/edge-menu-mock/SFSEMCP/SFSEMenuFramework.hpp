#pragma once
namespace ImGuiMCP {
using ImGuiCol=int;
inline constexpr ImGuiCol ImGuiCol_Text=0;
struct ImVec4 {float x,y,z,w;};
void TextUnformatted(const char*,const char* = nullptr); void TextWrapped(const char*,...);
bool Checkbox(const char*,bool*); bool SliderFloat(const char*,float*,float,float,const char* = "%.3f",int=0);
bool IsItemDeactivatedAfterEdit(); bool Combo(const char*,int*,const char* const[],int,int=-1);
void Separator(); bool Button(const char*); void SameLine(float=0,float=-1);
bool BeginTabBar(const char*,int=0); bool BeginTabItem(const char*,bool* = nullptr,int=0); void EndTabBar(); void EndTabItem();
}
namespace SFSEMenuFramework {bool IsInstalled(); unsigned GetMenuFrameworkAPIVersion();void SetSection(const char*);void AddSectionItem(const char*,void(*)());}

using MockMenuFunction=void(*)();
MockMenuFunction ResolveMockMenuFunction(const char* name);
template<class T> T GetMenuFrameworkFunction(const char* name){return reinterpret_cast<T>(ResolveMockMenuFunction(name));}
