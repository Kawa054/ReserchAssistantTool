# ODSAT

Origami Dynamical Systems Analysis Toolkit は折り紙の写像を反復し、軌道と折り曲面を表示します。Windows 版とブラウザ版は `src/main.cpp`、Dear ImGui の各画面、ImPlot、計算処理を共有します。ブラウザ版の描画には WebGL 2 を使います。

## 解析する系

「解析ウィンドウ」と「折り目作成ツール」の左上で系を切り替えます。3 系とも JSON で保存・再読込できます。Maxwell とスピドロンは選択するとすぐに計算します。左の設定を変えると軌道と立体が連動して更新されます。「再生」または Step で途中の形状を確認し、表示した段までを OBJ 形式で出力できます。

3D 表示では紙の両面を照らし、画面の左上からの主光と右側からの補助光がカメラに追従します。「3D Model Settings」の「Lighting & Material」で環境光と拡散光の強さを調節できます。「カメラに光源を追従」をオフにすると光源位置を手動で指定できます。「Flat faces」で面ごとの陰影と頂点法線を補間した陰影を切り替えられます。

### Maxwell チューブ

周方向のセル数 N、展開図の角度 α（度）、初期半径 R、傾き（ラジアン）、非対称成分の振幅を指定します。既定値は N = 10、α = 38 度、3 リングです。グラフには各リングの半弦長 d = |A[n+1] − A[n]| / 2 の平均・最小・最大を表示します。グラフをクリックすると対応する段の立体を表示します。

初期境界は t = 2πn/N とし、A の半径は R(1 + radialWave cos(2t+0.34))、高さは heightWave sin(2t+0.55) です。隣接する A の中点から見た B の角度は tilt + tiltWave cos(2t+0.4) です。3 振幅を 0 にすると回転対称になります。伝播には 2N 頂点すべてを使います。各リングで三球交差の同じ符号の枝を 6 段更新し、途中で失敗したリングは棄却します。

#### 左右非対称のセル

「折り目作成ツール」で Maxwell を選び、「左右の辺長」を開いてセル n を選びます。左の黄色い点 B をドラッグすると、そのセルの ℓL = |AₙBₙ|、ℓR = |BₙAₙ₊₁| が変わります。辺長欄のドラッグや Ctrl + クリックで数値も指定できます。平面三角形の反転は拒否します。立体の初期境界は |ℓL − ℓR| < |Aₙ₊₁ − Aₙ| < ℓL + ℓR が必要です。境界 B は指定された二つの球の交円上で位置を決めます。各段で平面の3辺長を独立に使い、周方向の回転対称性を仮定せずに伝播します。

JSON の `parameters.offsets` は各セルの平面 B の変位 [dx,dy] を並べた N 行の配列です。MCP の `simulate_maxwell` にも同じ配列を渡せます。任意の非一様なモジュールを GUI に読み込む場合は、`parameters.material` に `module_uv`（A,B,C,D,E,F の順で各 N 点）、`periods`（長手・周方向の周期）、`boundary0`（A₀,B₀,…の順に 2N 個の3次元座標）を指定します。各セルの周方向座標は切断線をまたいでも連続に並べます。

#### 研究用の周期軌道

[A Discrete Curvature Action for Origami Dynamical Systems](https://arxiv.org/abs/2611.36577) の図11に対応する手元用の版では、最初の画面で例を選択し、「解析ウィンドウ」の「再生」で1リングずつ表示できます。1ステップは境界から次の境界への空間的な伝播です。平坦状態からの折り畳みや有限厚の衝突は扱いません。

初期角・半長 2N−3 組、剛体配置、材料座標と周期だけを含む補足資料形式のファイルから、以下のコマンドで前進計算できます。任意のオフライン計算用に Python と mpmath 1.3.0 を使います。通常のデスクトップ版・ブラウザ版に Python は不要です。

```powershell
python scripts/maxwell_forward.py forward-angle-state.json P1.json
```

高精度計算は初期境界から無補正で反復し、閉じる前の始終端の最大頂点距離を `forward.seam` に記録します。アプリはこの出力の `checkpoints` を使い、各リングを倍精度で再計算して境界誤差が 1e-7 以下なら次の計算に高精度由来の境界を使います。超えればそのリングを破棄して停止します。最終境界と初期境界が 1e-10 未満で一致した場合に限りメッシュを接合します。「高精度境界と照合」を外すか点 B を動かすと、初期境界から倍精度だけで計算します。この場合は丸め誤差で伝播が止まることがあります。編集後の周期解の探索は行いません。

通常版のパッケージ作成後、`python scripts/package_research.py <フォルダ>` で手元の P1.json、P2n.json、P3.json、P4.json を同梱した ODSAT-Research.html と ODSAT-Research.zip を作成できます。これらのデータは公開用 Pages に含めません。

### スピドロン

四角形の C2 対称な局所解を追います。s は縮小率、rotation は展開図の相対回転角（ラジアン）です。内側の正方形が外側の内部にある範囲で、0 < rotation < π/2 と s(cos(rotation) + sin(rotation)) < 1 を満たすように設定します。相図をクリックして初期値を変更できます。θ は対角線 P0P2 の符号付き二面角（ラジアン）、I は対角線の半長をその段の辺長で割った値です。

2 つの円周角を初期値 (−θ, θ) から減衰 Newton 法で求め、次の段では直前の解を初期値に使います。平坦な特異点や収束しない段では停止します。他の枝に解が存在する可能性があります。両系とも辺長拘束を扱い、面同士の自己交差は判定しません。

各モデルの背景は Imada・Tachi の [Maxwell origami tube](https://journals.aps.org/prresearch/abstract/10.1103/PhysRevResearch.7.013032) と Imada・Hull・Ku・Tachi の [Nonlinear Kinematics of Recursive Origami Inspired by the Spidron](https://arxiv.org/abs/2403.09278) を参照してください。

## モジュールの編集と SVG

「折り目作成ツール」で左に単一モジュール、右に全体を表示します。「辺の記号」で寸法記号を切り替え、カーソルを辺に合わせると実際の長さを確認できます。ホイールで拡大、右ドラッグで移動します。SVG の記号やハンドルは出力せず、辺だけを保存します。

### Maxwell チューブとスピドロン

両系のパラメータと初期条件は解析画面と共有されます。JSON は `system`、`steps`、`parameters` を保存します。「データロード」で開くと系も切り替わります。

- Maxwell の単一モジュールは最初のリングの周方向 1 区画、6 段・12 面です。中央の黄色い点を左右に動かすと α が変わります。a = 1 / (cos α + sin α)、b = √2 a sin α です。N とリング数で全体を指定し、上下を貼り合わせます。
- スピドロンの単一モジュールは外側と内側の正方形の間の 8 面です。内側の黄色い頂点を動かすと縮小率 s と回転角が変わります。各層の外辺を 1 とした辺長を r1、r2、内辺を s と表します。第 k 層の実長は各値に s^k を掛けた値です（k は 0 始まり）。中心には最後の正方形の穴が残ります。

山谷は表示する解の 3D 三角形の向きと隣接面の位置から各辺ごとに計算します。折り線が平坦な場合、または計算が止まり両側の面が得られない場合は灰色の U です。黒は切り出した図の入出力端です。平面条件を満たす範囲では、立体の計算が途中で止まっても SVG を出力できます。展開図の上限は Maxwell で N × リング数 × 6 が 30000 以下、スピドロンで最内辺が 1e-10 以上です。

### 環状折り紙

「折り目作成ツール」に環状折り紙の 1 モジュールと全体の折り目を並べています。左で段数 n、周方向の個数 N、表示するリング数を指定します。1 モジュールは周方向 1 個、長手方向 1 リングに含まれる n 段分です。「全体のリング数」は展開図専用で、解析時の反復回数から独立しています。

1. 単一モジュールの丸い頂点をドラッグします。周方向の両端は連動し、つなぎ目に対応する頂点も動きます。幅の変更は「モジュール幅」で行います。三角形が裏返る移動は止まります。
2. 左の表で段 i を選ぶと、単一モジュール上でその段の $\ell_{i,L}$、$\ell_{i,M}$、$\ell_{i,R}$ が強調されます。辺長の入力欄にマウスを合わせると、その長さに対応する辺だけが光ります。「辺の記号」で表示を切り替えられます。記号が重なる場所では辺にマウスを合わせて記号と値を確認してください。

   各段で U1、U2、U3 から新点 P までの長さは順に R、M、L です。添字の M は中央の辺を表し、山谷の指定とは独立しています。g オフなら次の組は (P, U3, P′)、オンなら (U1, P, U3) です。P′ は隣のモジュールの P です。最終段の g は次のリングへの接続に効きます。
3. 表のボタンまたは辺をクリックして山（赤実線）と谷（青破線）を切り替えます。中央 M の山谷は解析時の σ に反映します。左右 L・R は未指定（灰色）も選べる作図用の指定です。入出力端は黒で、周方向の両端は接合後の折り方を示します。左右の指定は JSON の任意項目 `creases.L` と `creases.R` に保存されます。古いファイルでは未指定です。
4. 「単一モジュール SVG」「全体の折り目 SVG」で表示の拡大率や段番号に依存しないベクトル図を保存します。SVG のグループ M、V、U、B はそれぞれ山、谷、未指定、入出力端を表します。上下の接合辺には `data-seam="true"` が付きます。共有辺は一度だけ出力されます。

### 環状折り紙を平面に並べるときの制約

このエディターは同じ幅を平行移動して並べる展開図を扱います。まず中央の辺で 2 枚の三角形を開いて各段の幅を求め、共通の幅で接続し、得られた全辺長を入力と比較します。最大相対差が 0.001% を超える場合は「参考図」と表示し、SVG のファイル名に `-schematic` を付けます。元の入力値は図を表示しただけでは置き換わりません。「図の辺長を採用」を押すと参考図の寸法を設計値に反映して頂点を編集できます。変更前の値は「元に戻す」で 1 回分戻せます。

全段で g がオンのときは片側しか更新されないため参考図になります。倍率 s が 1 以外で複数リングを表示する場合も、同じ幅の接続参考図です。参考図は実寸の型紙には使えません。平面で辺長が合う場合も、実際に折れることや自己交差がないことまでは判定しません。

## 体験版

配布された `ODSAT.html` を PC の Chrome または Edge で開きます。Web サーバーやインストールは不要です。Windows 版のダウンロードボタンも使う場合は、同じ場所に `ODSAT-Windows-x64.zip` を置いてください。

1. 「データロード」で `coupled` を選び「ロード」を押します。
2. 「解析ウィンドウ」で「解析実行」を押すと、複数の初期条件の軌道を表示します。
3. 「クリック描画」に切り替え、横軸 θ が −0.63、縦軸 I が 0.59 付近をクリックします。右側の立体は左ドラッグで回転、右ドラッグで移動、ホイールで拡大縮小できます。
4. 「折り目作成ツール」で辺長や山谷を編集できます。別のデータを試すときは「データロード」に戻ります。

ブラウザで選択した JSON はタブ内のメモリに読み込みます。外部へのアップロードや MCP 接続はありません。再読み込みで状態は消えます。フォントは必要な文字を収録した M PLUS 1p を使用します。ブラウザ版では JSON は 1 MiB 以下、n は 64 以下、N は 512 以下です。計算量が大きいときは出力コンソールを確認して分割数や反復回数を減らしてください。

<a id="desktop"></a>
## Windows 版

`ODSAT-Windows-x64.zip` を展開して `ODSAT.exe` を起動します。`examples` にサンプル 3 件を同梱しています。OpenGL 3.3 とメイリオが必要です。

ソースからビルドする場合は、CMake と MinGW-w64 の gcc、g++、mingw32-make を使用します。GLFW は同梱ソースからビルドします。

```powershell
cmake -S . -B .odsat/desktop -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++
cmake --build .odsat/desktop --parallel 4
.\.odsat\desktop\ReserchAssistTool.exe
```

別の PC ではクローンしたフォルダを PowerShell で開き、上のコマンドを実行してください。ビルド済みファイルと研究用の周期軌道データは Git の配布対象から外しています。手元の `ODSAT-Research.zip` にある `examples` フォルダをリポジトリ直下に置き、そこから起動すると、4 件の周期軌道を選択できます。

## Codex 用のローカル MCP

標準入出力で動く独立した Node.js プロセスです。Windows 版と同じ C++ の計算を、画面を持たない専用 WASM として呼び出します。起動中の GUI の選択状態や画面にはアクセスしません。HTTP サーバー、API キー、任意パスの読み書きは使いません。

配布された `ODSAT-MCP.zip` なら、展開したフォルダで Node.js 22 以上を使って以下を実行します。ソースからの場合は先に次節のビルドを行います。

```powershell
npm ci --omit=dev --ignore-scripts
codex mcp add odsat -- node (Resolve-Path -LiteralPath .\mcp\server.mjs).Path
codex mcp get odsat
```

登録後は Codex の新しいセッションから、例えば「odsat の coupled で N を 10、12、14 に変えて 100 ステップ後の d の範囲を比較して」と依頼できます。登録を外す場合は `codex mcp remove odsat` を使います。

| ツール | 入出力 |
|---|---|
| `list_presets` | coupled、signed、asymmetric のパラメータと初期条件 |
| `compute_orbit` | 初期点を含む [d, ρ] の列と有効ステップ数。513～10000 ステップは `summaryOnly: true` で要約 |
| `sweep_N` | `values` で指定した最大 128 個の N それぞれの停止位置、d の最小・最大、終点 |
| `generate_surface` | 頂点数、面数、範囲、完了ステップ数。1024 面以下は `includeMesh: true` で頂点と三角形の添字も取得可能 |
| `simulate_maxwell` | N, alphaDeg, radius, tilt, tiltWave, radialWave, heightWave → 段ごとの [step, meanD, minD, maxD] と形状情報 |
| `simulate_spidron` | s, rotation, theta, I → 各層の [theta, I] と形状情報 |

上の 4 ツールは環状折り紙用です。下の 2 ツールは引数を省くと GUI の既定例を使います。`steps` は 1〜128、`includeMesh: true` は指定段数で 1024 面以下の場合に使えます。`completed` は完成した段数、`stoppedAt` は最初に失敗した段、`error` はその理由です。

実験条件の指定例

```json
{
  "preset": "coupled",
  "parameters": { "N": 10, "s": 1, "mu": 0 },
  "initial": { "d": 0.45, "rho": 1.2 },
  "allowNegative": true,
  "steps": 12
}
```

独自データは `preset` を省き、`design` にデスクトップ版 JSON の内容を、`initial` に初期点を渡します。ρ はラジアンで、相図の横軸が ρ、縦軸が d です。既存データで mu がない場合は 0 とします。負の d を許す場合は GUI の「負の値を許容」も合わせてください。

### 計算結果の読み方

- 軌道の `stoppedAt` は最初に棄却した反復番号です。成功時は null です。
- 3D は形状が定義できるところまでを返します。例えば対称系の d = 0 では写像が計算可能でも三球交差が退化し、立体の生成が止まる場合があります。`surfaceSteps` と `orbitSteps` を区別してください。
- パラメータ走査の結果は有限回の数値実験です。カオスの判定は行いません。

## 開発とテスト

Python 3.12、Node.js 24、Emscripten 4.0.23 で検証しました。SDK が有効なシェルか、次の手順で作るプロジェクト専用 SDK を使います。

```powershell
git clone --depth 1 --branch 4.0.23 https://github.com/emscripten-core/emsdk.git .odsat/emsdk
python .odsat/emsdk/emsdk.py install 4.0.23
python .odsat/emsdk/emsdk.py activate 4.0.23
npm ci --ignore-scripts
npm run build
npm test
# 上の Windows 版ビルドも完了してから配布物を作成
python scripts/package_release.py
npm run test:browser
```

個別ビルドは `python scripts/build.py --mcp-only` または `--web-only` で実行できます。Chrome を使うブラウザテストは GitHub Pages と同じサブパスをローカルで再現し、描画とファイル入出力を確認します。`npm run preview` で静的ファイルを [localhost](http://127.0.0.1:4173/) に配信できます。

## GitHub Pages

GitHub の Settings → Pages → Source で GitHub Actions を選びます。Actions → ODSAT → Run workflow で main を選び、公開する場合だけ publish をオンにします。PR や通常のビルドでは公開されません。配信対象は `.odsat/site` のみです。MCP、作業ディレクトリ、研究データ一式は含みません。サンプルの対象は `scripts/build.py` の EXAMPLES で明示します。

## 主な依存

- GUI は Dear ImGui 1.93.1 docking、ImPlot 1.1。Windows は GLFW 3.5.1 と GLAD、ブラウザは Emscripten の GLFW と WebGL 2 を使用します。
- 計算は同梱の GLM、データ入出力は nlohmann/json 3.12.0 です。
- MCP の実行用パッケージは公式 SDK のサーバーと Zod です。クライアント SDK と Playwright Core はテスト専用です。
- ライセンスは同梱の NOTICE.txt、OFL.txt と各ライブラリの配布元を参照してください。
