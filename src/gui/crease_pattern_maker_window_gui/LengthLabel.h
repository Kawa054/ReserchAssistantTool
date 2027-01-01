#pragma once
#include "ModulePattern.h"
#include "imgui.h"
#include <cfloat>
#include <cstdio>

namespace crease {
// The subscript identifies the length parameter, independently of the fold sign.
struct LengthLabel {
    const char* simple = nullptr;
    char subscript[16];
    float size = ImGui::GetFontSize();
    float baseWidth, width;

    LengthLabel(int step, Side side) {
        const char role = side == Side::L ? 'L' : side == Side::M ? 'M' : 'R';
        std::snprintf(subscript,sizeof(subscript),"%d,%c",step,role);
        baseWidth = ImGui::CalcTextSize("ℓ").x;
        width = baseWidth + ImGui::GetFont()->CalcTextSizeA(size*.82f,FLT_MAX,0,subscript).x;
    }
    explicit LengthLabel(const Edge& e) : LengthLabel(e.step,e.side) {
        simple = e.label;
        if (simple) width = ImGui::CalcTextSize(simple).x;
    }

    void draw(ImDrawList* list, ImVec2 pos, ImU32 color) const {
        if (simple) { list->AddText(pos,color,simple); return; }
        list->AddText({pos.x,pos.y-2},color,"ℓ");
        list->AddText(ImGui::GetFont(),size*.82f,{pos.x+baseWidth,pos.y+size*.29f},color,subscript);
    }
};
}
