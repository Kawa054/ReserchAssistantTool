#include "DataLoaderWindow.h"
#include "imgui.h"   // ImGuiの機能を使うためにインクルード
#ifdef __EMSCRIPTEN__
#include "BrowserFiles.h"
#else
#include <windows.h>
#endif
#include <cstdio>

// JSONとファイル読み込み用
#include <fstream>
#include <nlohmann/json.hpp>
#include "BoundaryDesignIO.h"
#include "LogSystem.h" // 出力コンソールにログを出すためにインクルード

// ★ コンストラクタ: マネージャを受け取り、メンバ変数に保存する
DataLoaderWindow::DataLoaderWindow(OrigamiDataManager *manager)
    : m_manager(manager)
{
    // ファイルパスのバッファを初期化
    memset(m_filePathBuffer, 0, sizeof(m_filePathBuffer));
}

void DataLoaderWindow::DrawContents()
{
    // タブバーを開始
    if (ImGui::BeginTabBar("DataLoaderTabBar"))
    {
        // 「使い方」タブ
        if (ImGui::BeginTabItem("使い方"))
        {
            DrawIntroductionTab();
            ImGui::EndTabItem();
        }

        // 「データロード」タブ
        if (ImGui::BeginTabItem("データロード"))
        {
            DrawDataLoaderTab();
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }
}

void DataLoaderWindow::DrawIntroductionTab()
{
    // Research examples are installed only in the local research package.
    static const bool examples=std::ifstream("examples/P1.json").good();
    if (examples) {
        ImGui::TextUnformatted("Maxwell チューブ    /    周期軌道");
        const char* names[]={"三葉結び    72","五葉結び    80","自明結び    72","八の字結び    128"};
        const char* paths[]={"P1","P2n","P3","P4"};
        for (int i=0;i<4;++i) {
            if (i) ImGui::SameLine();
            if (ImGui::Button(names[i])) {
                try {
                    std::ifstream file(std::string("examples/")+paths[i]+".json");
                    nlohmann::json j;
                    file>>j;
                    boundary::loadDesign(j,m_manager->design);
                    ImGui::SetWindowFocus("解析ウィンドウ");
                } catch (const std::exception& e) {
                    g_LogSystem.AddLog("読み込みエラー  %s",e.what());
                }
            }
        }
        ImGui::TextDisabled("例を選択し、解析ウィンドウの「再生」で境界の発展を確認できます。");
        ImGui::Separator();
    }
    ImGui::Spacing();
    ImGui::TextWrapped("「解析ウィンドウ」の左上で、環状折り紙、Maxwell チューブ、スピドロンを選択できます。");
    ImGui::TextWrapped("「折り目作成ツール」でも同じ3系を選べます。頂点をドラッグして調整し、単一・全体のSVGや再編集用のJSONを保存できます。");
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    if (ImGui::CollapsingHeader("データ読み込みウィンドウ"))
    {
        ImGui::Indent();  // テキストを少しインデントして見やすくする
        ImGui::Spacing(); // ヘッダーと最初のテキストの間に余白を追加
        ImGui::TextWrapped("「データロード」タブから、解析対象となる折り紙の構造を定義したJSONファイルを読み込みます。");
        ImGui::Spacing();
        ImGui::BulletText("「...」ボタンを押してファイルを選択してください。");
        ImGui::BulletText("ファイルパスが設定されたら、「ロード」ボタンを押してデータを読み込みます。");
        ImGui::BulletText("読み込みの成否は下部の「出力コンソール」に表示されます。");
        ImGui::Spacing(); // 最後のテキストとUnindentの間に余白を追加
        ImGui::Unindent();
    }

    ImGui::Spacing(); // ヘッダー同士の間に余白を追加

    if (ImGui::CollapsingHeader("解析ウィンドウ"))
    {
        ImGui::Indent();
        ImGui::Spacing();
        ImGui::TextWrapped("左のパラメータや相図の初期値を変更すると、軌道と立体を確認できます。Maxwellではグラフ上でリングを選べます。");
        ImGui::Spacing();
        ImGui::Unindent();
    }

    ImGui::Spacing(); // ヘッダー同士の間に余白を追加

    if (ImGui::CollapsingHeader("折り目作成ツール"))
    {
        ImGui::Indent();
        ImGui::Spacing();
        ImGui::TextWrapped("解析結果や手動操作によって、折り紙の展開図（Crease Pattern）を視覚的に編集するツールです。");
        ImGui::Spacing();
        ImGui::Unindent();
    }

    ImGui::Spacing(); // 最後のヘッダーとセパレータの間に余白を追加
    ImGui::Separator();
    ImGui::Spacing(); // セパレータの下に余白を追加
#ifdef __EMSCRIPTEN__
    if (ImGui::Button("Windows 版をダウンロード"))
        EM_ASM({ window.location.href = './ODSAT-Windows-x64.zip'; });
#endif
}

void DataLoaderWindow::DrawDataLoaderTab()
{
    ImGui::Spacing();
    ImGui::Text("解析するデータファイルをロードします。");
#ifdef __EMSCRIPTEN__
    if (EM_ASM_INT({ return Module.selectedJSON || 0; })) {
        EM_ASM({ Module.selectedJSON = 0; });
        std::snprintf(m_filePathBuffer, sizeof(m_filePathBuffer), "/input.json");
    }
    ImGui::Text("サンプル");
    for (const auto name : {"coupled", "signed", "asymmetric"}) {
        ImGui::SameLine();
        if (ImGui::Button(name))
            std::snprintf(m_filePathBuffer, sizeof(m_filePathBuffer), "/%s.json", name);
    }
#endif
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::PushItemWidth(400.0f); // 入力欄の幅を400ピクセルに固定
    ImGui::InputText("ファイルパス", m_filePathBuffer, sizeof(m_filePathBuffer));
    ImGui::PopItemWidth(); // 幅の指定を元に戻す
    ImGui::SameLine();
    if (ImGui::Button("...##OpenFile"))
    {
#ifdef __EMSCRIPTEN__
        SelectBrowserFile();
#else
        OPENFILENAMEA ofn;
        char szFile[MAX_PATH] = {0};

        ZeroMemory(&ofn, sizeof(ofn));
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = NULL; // 親ウィンドウのハンドル (NULLでも可)
        ofn.lpstrFile = szFile;
        ofn.nMaxFile = sizeof(szFile);
        ofn.lpstrFilter = "JSON Files\0*.json;\0All Files\0*.*\0";
        ofn.nFilterIndex = 1;
        ofn.lpstrFileTitle = NULL;
        ofn.nMaxFileTitle = 0;
        ofn.lpstrInitialDir = NULL;
        ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR; // カレントディレクトリを変更しないフラグを追加

        if (GetOpenFileNameA(&ofn) == TRUE)
        {
            // 選択されたファイルパスをバッファにコピー
            strcpy_s(m_filePathBuffer, sizeof(m_filePathBuffer), ofn.lpstrFile);
        }
#endif
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    if (ImGui::Button("ロード"))
    {
        if (strlen(m_filePathBuffer) == 0)
        {
            g_LogSystem.AddLog("[エラー] ファイルが選択されていません。");
            return;
        }

        std::ifstream file(m_filePathBuffer);
        if (!file.is_open())
        {
            g_LogSystem.AddLog("[エラー] ファイルを開けませんでした: %s", m_filePathBuffer);
            return;
        }

        try
        {
            nlohmann::json j;
            file >> j; // ファイルからJSONをパース
            if (j.contains("system") && j.at("system")!="annular") {
                boundary::loadDesign(j,m_manager->design);
                g_LogSystem.AddLog("[成功] %s  %s",m_manager->design.tube() ? "Maxwell" : "Spidron",m_filePathBuffer);
                return;
            }

            // JSONからOrigamiData構造体にデータを移す
            m_origamiData.n = j["parameters"]["n"];
            m_origamiData.s = j["parameters"]["s"];
            m_origamiData.mu = j["parameters"].value("mu", 0.0);
            m_origamiData.N = j["parameters"]["N"];
            m_origamiData.k = j["data"]["k"].get<std::vector<int>>();
            m_origamiData.sigma = j["data"]["sigma"].get<std::vector<std::string>>();
            m_origamiData.l_L = j["data"]["l_L"].get<std::vector<double>>();
            m_origamiData.l_M = j["data"]["l_M"].get<std::vector<double>>();
            m_origamiData.l_R = j["data"]["l_R"].get<std::vector<double>>();
            const auto drawing = j.value("creases", nlohmann::json::object());
            m_origamiData.foldL = drawing.value("L", std::vector<std::string>{});
            m_origamiData.foldR = drawing.value("R", std::vector<std::string>{});
            // Validate before exposing arrays to the simulation and the editor.
            const auto &data = m_origamiData;
            const auto n = static_cast<size_t>(data.n);
            bool valid = data.n > 0 && data.N >= 3 && data.s > 0 &&
                data.k.size() == n && data.sigma.size() == n && data.l_L.size() == n &&
                data.l_M.size() == n && data.l_R.size() == n;
#ifdef __EMSCRIPTEN__
            valid = valid && data.n <= 64 && data.N <= 512;
#endif
            for (size_t i = 0; valid && i < n; ++i)
                valid = (data.k[i] == 0 || data.k[i] == 1) &&
                    (data.sigma[i] == "M" || data.sigma[i] == "V") &&
                    data.l_L[i] > 0 && data.l_M[i] > 0 && data.l_R[i] > 0;
            for (const auto* side : {&data.foldL, &data.foldR}) {
                valid = valid && (side->empty() || side->size() == n);
                for (const auto& fold : *side)
                    valid = valid && (fold == "U" || fold == "M" || fold == "V");
            }
            if (!valid) {
                g_LogSystem.AddLog("[エラー] 折り目のデータまたは配列の長さが不正です。");
                return;
            }
            m_origamiData.isLoaded = true; // 読み込み成功フラグを立てる

            // ★ ここが重要: 読み込んだデータをデータ共有マネージャに渡す
            if (m_manager)
            {
                m_manager->SetData(m_origamiData);
            }

            g_LogSystem.AddLog("[成功] ファイルをロードし、システム全体に反映しました: %s", m_filePathBuffer);
        }
        catch (const std::exception &e)
        {
            g_LogSystem.AddLog("[エラー] JSONのパースに失敗しました: %s", e.what());
            m_origamiData.isLoaded = false;
        }
    }
    ImGui::Spacing();
}
