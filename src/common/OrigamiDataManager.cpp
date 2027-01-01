#include "OrigamiDataManager.h"

// コンストラクタ
OrigamiDataManager::OrigamiDataManager()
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
    ++m_loadVersion;
    design.system = 0;
}

// UIからの変更を反映する
void OrigamiDataManager::UpdateData(const OrigamiData &data)
{
    m_data = data;
    // UI操作による更新なので、isLoadedの状態は維持（もしくはtrueに設定）
    m_data.isLoaded = true;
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
