#pragma once

#include "imgui.h"
#include <vector>
#include "SettingsWindow.h" // DiagramSettings を使うため

// (Orbit 構造体は変更なし)
struct Orbit
{
    ImVec2 initial_point;
    std::vector<float> x_data;
    std::vector<float> y_data;
};

// 力学系の「親」となる抽象基底クラス
class DynamicalSystem
{
public:
    virtual ~DynamicalSystem() {}

    // 軌道生成の共通ロジック (一括計算用)
    Orbit generateOrbit(ImVec2 initial_point, const DiagramSettings &settings) const;

    // ★ `protected` から `public` に変更 ★
    // 子クラスが必ず実装しなければならない「数式」部分
    // アニメーションのために外部 (PhaseDiagramWindow) から呼び出せるようにする
    virtual ImVec2 mapFunction(const ImVec2 &point, const DiagramSettings &settings) const = 0;
};