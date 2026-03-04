#include "OrigamiDataManager.h"

// コンストラクタ
OrigamiDataManager::OrigamiDataManager()
    : m_dirty(false)
{
    // 初期化が必要な場合はここで行う
    // 例: デフォルト値の設定など
    m_data.n = 3;
    m_data.s = 1.0;
    m_data.mu = 0.00;
    m_data.N = 12;
    m_data.isLoaded = false;
}

// デストラクタ
OrigamiDataManager::~OrigamiDataManager()
{
}

// 外部(ファイルロード等)からデータをセットする
void OrigamiDataManager::SetData(const OrigamiData &data)
{
    m_data = data;
    m_data.isLoaded = true; // ロード済みとする
    m_dirty = true;         // UIに通知するためにフラグを立てる
}

// UIからの変更を反映する
void OrigamiDataManager::UpdateData(const OrigamiData &data)
{
    m_data = data;
    // UI操作による更新なので、isLoadedの状態は維持（もしくはtrueに設定）
    m_data.isLoaded = true;

    // UI自身が変更しているので、再通知(m_dirty)は不要
    // ※もし「設定画面A」の変更を「設定画面B」に通知したい場合は
    // ここでも m_dirty = true にする設計も考えられます。
}

// データを取得する
const OrigamiData &OrigamiDataManager::GetData() const
{
    return m_data;
}

// データへのポインタを取得する
OrigamiData *OrigamiDataManager::GetDataPtr()
{
    return &m_data;
}

// 更新フラグを確認・消費する
bool OrigamiDataManager::ConsumeDirtyFlag()
{
    if (m_dirty)
    {
        m_dirty = false; // フラグを消費（リセット）
        return true;     // 更新があったことを伝える
    }
    return false;
}