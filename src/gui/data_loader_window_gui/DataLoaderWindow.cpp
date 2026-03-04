#include "DataLoaderWindow.h"
#include "imgui.h"   // ImGuiの機能を使うためにインクルード
#include <windows.h> // Windows APIを使うためにインクルード (ファイルダイアログ用)

// JSONとファイル読み込み用
#include <fstream>
#include <nlohmann/json.hpp>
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
    ImGui::Spacing();
    ImGui::TextWrapped("アプリケーションの基本的な使い方を以下に記載しておきます。");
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
        ImGui::TextWrapped("ロードしたデータに基づいて、力学系の解析を行います。スライダーや入力ボックスで各種パラメータを調整し、「解析実行」ボタン（仮）を押すと計算が開始されます。");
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
    ImGui::TextWrapped("何かあればこちらまでお願いします。: test@gmail.com(test mail)");
}

void DataLoaderWindow::DrawDataLoaderTab()
{
    ImGui::Spacing();
    ImGui::Text("解析するデータファイルをロードします。");
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::PushItemWidth(400.0f); // 入力欄の幅を400ピクセルに固定
    ImGui::InputText("ファイルパス", m_filePathBuffer, sizeof(m_filePathBuffer));
    ImGui::PopItemWidth(); // 幅の指定を元に戻す
    ImGui::SameLine();
    if (ImGui::Button("...##OpenFile"))
    {
        // Windowsのファイル選択ダイアログを開く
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

            // JSONからOrigamiData構造体にデータを移す
            m_origamiData.n = j["parameters"]["n"];
            m_origamiData.s = j["parameters"]["s"];
            m_origamiData.mu = j["parameters"]["mu"];
            m_origamiData.N = j["parameters"]["N"];
            m_origamiData.k = j["data"]["k"].get<std::vector<int>>();
            m_origamiData.sigma = j["data"]["sigma"].get<std::vector<std::string>>();
            m_origamiData.l_L = j["data"]["l_L"].get<std::vector<double>>();
            m_origamiData.l_M = j["data"]["l_M"].get<std::vector<double>>();
            m_origamiData.l_R = j["data"]["l_R"].get<std::vector<double>>();
            m_origamiData.isLoaded = true; // 読み込み成功フラグを立てる

            // ★ ここが重要: 読み込んだデータをデータ共有マネージャに渡す
            if (m_manager)
            {
                m_manager->SetData(m_origamiData);
            }

            g_LogSystem.AddLog("[成功] ファイルをロードし、システム全体に反映しました: %s", m_filePathBuffer);
        }
        catch (const nlohmann::json::exception &e)
        {
            g_LogSystem.AddLog("[エラー] JSONのパースに失敗しました: %s", e.what());
            m_origamiData.isLoaded = false;
        }
    }
    ImGui::Spacing();
}