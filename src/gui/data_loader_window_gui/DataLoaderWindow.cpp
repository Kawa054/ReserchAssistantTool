#include "DataLoaderWindow.h"

DataLoaderWindow::DataLoaderWindow()
{
    // ファイルパスのバッファを初期化
    memset(m_filePathBuffer, 0, sizeof(m_filePathBuffer));
}

void DataLoaderWindow::DrawContents()
{
    ImGui::Text("データファイルをロードします。");
    // ファイルパス入力欄
    ImGui::InputText("ファイルパス", m_filePathBuffer, sizeof(m_filePathBuffer));
    ImGui::SameLine();
    if (ImGui::Button("...##OpenFile")) // "..." ボタンにユニークなIDを付与
    {
        // TODO: ファイル選択ダイアログを開く処理を実装
    }

    // ロードボタン
    if (ImGui::Button("ロード"))
    {
        // TODO: m_filePathBufferのパスからデータをロードする処理を実装
    }
}
