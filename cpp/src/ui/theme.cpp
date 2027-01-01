#include "theme.h"

#include <cmath>

Theme TH;

static ImU32 H(unsigned rgb, float a = 1) { return IM_COL32((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, (int)(a * 255)); }
ImVec4 col4(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }

void Theme::set(bool d) {
  dark = d;
#define C(name, l, k) name = H(d ? k : l);
  C(bg, 0xffffff, 0x16191d) C(pn, 0xf0f2f5, 0x1f2328) C(ln, 0xd2d7de, 0x353b43) C(ink, 0x1d232a, 0xe3e7ec) C(mut, 0x5d6873, 0x9aa4ae)
  C(acc, 0xc2410c, 0xff8a4c) C(feed, 0x1457b8, 0x6fb1ff) C(arc, 0x0b7a4b, 0x4fd39a) C(thr, 0x8a2bb3, 0xd795f5) C(rap, 0xc2410c, 0xff8a4c) C(comp, 0x8f7d00, 0xffe14d)
  C(sel, 0xcfe0f7, 0x2d4663) C(act, 0xeef4fb, 0x1d2530) C(exe, 0xffe3c9, 0x54341d)
  C(g, 0x1457b8, 0x7db8ff) C(m, 0x8a2bb3, 0xd795f5) C(ax, 0x1a221d, 0xe3e9e4) C(ijk, 0x0b6b6b, 0x5fd0d0) C(fsx, 0xb1340a, 0xff9d6b)
  C(var, 0x9a5b00, 0xf0bd4f) C(kw, 0xb3124e, 0xff86ac) C(cm, 0x4c7a5c, 0x86b596) C(no, 0x8b958e, 0x6f7d75) C(prog, 0x0b7a4b, 0x4fd39a)
  C(stockE, 0x7b858d, 0x8f9aa2) C(lim, 0xd1242f, 0xff6b6b) C(dch, 0xfff0c2, 0x473b14) C(dchx, 0xffcf55, 0x8a6b10)
  C(ddel, 0xffdcd6, 0x4d2620) C(dadd, 0xd5f1de, 0x1d4530) C(dpad, 0xe8ebe5, 0x262d29)
  C(ch, 0x1f5fae, 0x3b82d6) C(chi, 0xffffff, 0xffffff) C(chh, 0x2d70c4, 0x4a90e0) C(chon, 0xdbe8f7, 0x23384f) C(chont, 0x0f2f57, 0xd6e6f7)
  C(err, 0xc62f22, 0xff6b5e) C(warn, 0xb7791f, 0xf0bd4f) C(bp, 0xc62f22, 0xff6b5e) C(find, 0xfff0a8, 0x5a4b10) C(findCur, 0xffc94a, 0x8a6b10)
  C(gutter, 0xf4f6f8, 0x1a1d21) C(gutterTxt, 0x8b949e, 0x6f7a85) C(curLine, 0xeef4fb, 0x1d2530) C(plotTop, 0xe4ebf4, 0x232a33)
#undef C
  stock = d ? IM_COL32(170, 180, 190, 41) : IM_COL32(120, 130, 140, 51);
}

void Theme::apply(float s) const {
  ImGuiStyle& st = ImGui::GetStyle();
  st = ImGuiStyle();
  st.WindowRounding = 0; st.ChildRounding = 0; st.FrameRounding = 4; st.PopupRounding = 6; st.GrabRounding = 4; st.TabRounding = 4; st.ScrollbarRounding = 6;
  st.FramePadding = ImVec2(8, 5); st.ItemSpacing = ImVec2(6, 6); st.WindowPadding = ImVec2(10, 10); st.FrameBorderSize = 1; st.PopupBorderSize = 1; st.WindowBorderSize = 0;
  st.ScrollbarSize = 13; st.GrabMinSize = 12;
  st.ScaleAllSizes(s);
  ImVec4* c = st.Colors;
  auto V = [](ImU32 x, float a = 1) { ImVec4 v = col4(x); v.w *= a; return v; };
  c[ImGuiCol_Text] = V(ink); c[ImGuiCol_TextDisabled] = V(mut);
  c[ImGuiCol_WindowBg] = V(bg); c[ImGuiCol_ChildBg] = V(bg, 0); c[ImGuiCol_PopupBg] = V(bg);
  c[ImGuiCol_Border] = V(ln); c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);
  c[ImGuiCol_FrameBg] = V(bg); c[ImGuiCol_FrameBgHovered] = V(pn); c[ImGuiCol_FrameBgActive] = V(pn);
  c[ImGuiCol_TitleBg] = V(pn); c[ImGuiCol_TitleBgActive] = V(pn); c[ImGuiCol_MenuBarBg] = V(pn);
  c[ImGuiCol_ScrollbarBg] = V(bg, 0); c[ImGuiCol_ScrollbarGrab] = V(ln); c[ImGuiCol_ScrollbarGrabHovered] = V(mut, .7f); c[ImGuiCol_ScrollbarGrabActive] = V(mut);
  c[ImGuiCol_CheckMark] = V(acc); c[ImGuiCol_SliderGrab] = V(acc); c[ImGuiCol_SliderGrabActive] = V(acc);
  c[ImGuiCol_Button] = V(bg); c[ImGuiCol_ButtonHovered] = V(pn); c[ImGuiCol_ButtonActive] = V(ln);
  c[ImGuiCol_Header] = V(sel); c[ImGuiCol_HeaderHovered] = V(pn); c[ImGuiCol_HeaderActive] = V(sel);
  c[ImGuiCol_Separator] = V(ln); c[ImGuiCol_SeparatorHovered] = V(acc); c[ImGuiCol_SeparatorActive] = V(acc);
  c[ImGuiCol_Tab] = V(pn); c[ImGuiCol_TabHovered] = V(bg); c[ImGuiCol_TabSelected] = V(bg); c[ImGuiCol_TabDimmed] = V(pn); c[ImGuiCol_TabDimmedSelected] = V(bg);
  c[ImGuiCol_TabSelectedOverline] = V(acc);
  c[ImGuiCol_TableHeaderBg] = V(pn); c[ImGuiCol_TableBorderStrong] = V(ln); c[ImGuiCol_TableBorderLight] = V(ln); c[ImGuiCol_TableRowBg] = V(bg, 0); c[ImGuiCol_TableRowBgAlt] = V(pn, .5f);
  c[ImGuiCol_TextSelectedBg] = V(sel); c[ImGuiCol_NavCursor] = V(acc); c[ImGuiCol_ModalWindowDimBg] = ImVec4(0, 0, 0, dark ? .55f : .3f);
  c[ImGuiCol_ResizeGrip] = V(ln, 0); c[ImGuiCol_PlotHistogram] = V(feed); c[ImGuiCol_PlotLines] = V(feed);
}

ImU32 toolColor(double T) {
  // gyllent snitt gir godt adskilte farger
  double h = std::fmod(std::fabs(T) * 0.6180339887 + 0.12, 1.0);
  float r, g, b;
  ImGui::ColorConvertHSVtoRGB((float)h, TH.dark ? 0.55f : 0.75f, TH.dark ? 0.95f : 0.72f, r, g, b);
  return ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, 1));
}
