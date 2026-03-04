#pragma once

#include <vector>
#include <string>

// JSONデータの構造に対応するC++の構造体
struct OrigamiData
{
    // parameters
    int n = 0;
    double s = 0.0;
    double mu = 0.0;
    int N = 0;

    // data
    std::vector<int> k;
    std::vector<std::string> sigma;
    std::vector<double> l_L;
    std::vector<double> l_M;
    std::vector<double> l_R;

    // データが正常にロードされたかを示すフラグ
    bool loaded = false;
};