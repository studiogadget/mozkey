# Mozkey 個人用 Windows x64 版の保守

公式 [koyasi777/mozkey](https://github.com/koyasi777/mozkey) の `v1.4.0`（`1e1e7e4d25a30110789b045b2261482610417873`）が起点。作業は `fix/windows-profile-directory`、保管は `custom/v1.4.0`。main は同期専用。公式タグは変更しない。Releases、署名、公式候補用ワークフローは使わない。

## 修正の範囲

再適用するのは `57ae6597dd749ca91bbfe75951a917ec55e84731` 一件。テストを含み、文書と CI の変更に依存しない。次のパスは src/ からの相対パス。

- base/system_util.{cc,h}、base/windows_profile_internal.h、base/BUILD.bazel で Windows の取得結果を検査する。通常は LocalAppDataLow、AppContainer は既存の Packages から LocalLow への変換を使う。失敗した HRESULT と不正な値を破棄し、空の親に製品名を結合しない。失敗状態はプロセス内で保持し、再試行や別の保存先への切り替えはしない。明示指定の空文字はリセット、不正な指定では実プロファイルへ戻さない。
- base/config_file_stream.cc、password_manager.cc、process_mutex.cc、init_mozc.cc、run_level.cc、client/client.cc、client/server_launcher.cc、ipc/ipc_path_manager.cc で保存先がない場合のファイル操作を止める。IPC 読込は既存の Windows フォールバックを維持し、書込失敗時にはロックを保持しない。接続成功までは保証しない。
- dictionary/user_dictionary{,_storage}.cc、prediction/user_history_storage.cc、storage/lru_storage.cc、session/keymap.cc で空の名前が履歴や辞書、一時ファイル、デバッグ出力に流れないようにする。固定候補、Zenz フィードバック、打鍵音は既存の空判定を利用する。Mac の統計設定、Android JNI、IBus は Windows 対象外。
- base/system_util_test.cc、base/config_file_stream_test.cc、ipc/ipc_path_manager_test.cc が合成データによる回帰試験。実際の保護モードや仮想ドライブの動作は別途確認する。

ホスト内 TIP で ConfigSnapshot から ConfigHandler と user:// 設定、またはクライアントから IPC に到達し得る。既知フォルダー取得失敗時に空要素を飛ばす JoinPath とディレクトリ作成が組み合わさる。ホストの作業ディレクトリは保存先として信頼しない。SEC-001/003/004/007/010/011/018/019/020 に基づき、共通 JoinPath、相手の検証、サンドボックス、権限、通信、通常の保存先を維持する。構文検査では再解析ポイントやアクセス権は検証できない。保存先がない間の学習・設定の永続化は期待しない。

## 公式更新の取り込み

作業ツリーが空で、upstream が公式、origin が個人フォークと確認する。以下は v1.5.0 公開後の例。先に公式リリースの SHA とタグの指すコミットを照合する。

```powershell
git status -sb
git remote -v
git log --oneline v1.4.0..custom/v1.4.0
git show --stat 57ae6597dd749ca91bbfe75951a917ec55e84731
git fetch upstream --no-tags
git fetch upstream tag v1.5.0
git rev-parse 'v1.5.0^{commit}'
git diff v1.4.0 v1.5.0 -- src/base/system_util.cc src/base/config_file_stream.cc src/ipc/ipc_path_manager.cc
git switch -c custom/v1.5.0 v1.5.0
git grep -n -E 'Get(UserProfile|Logging)Directory|ConfigFileStream::GetFileName' -- src
```

公式タグ単体の失敗処理と実機結果を先に確認する。公式が同等の修正を含む場合は適用を終了し、旧ブランチを記録として残す。必要な場合のみ次を実行する。

```powershell
git cherry-pick -x 57ae6597dd749ca91bbfe75951a917ec55e84731
git diff --check v1.5.0 HEAD
git log --oneline v1.5.0..HEAD
```

競合時は git status で対象を確認する。特に SystemUtil のキャッシュ、BUILD の Windows 選択、設定と IPC の経路、辞書と履歴の保存処理は新しい公式実装を優先し、不足するガードとテストだけ移す。解決ファイルを git add して git cherry-pick --continue。判断できない場合は git cherry-pick --abort。文書は必要なら別途移植し、ベースと新 SHA を更新する。テスト後に git push -u origin custom/v1.5.0 を実行する。

## テストと MSI

[Windows ビルド手順](../build_mozc_in_windows.md) に従い x64 で VS、SDK、.NET、WiX、Bazelisk、依存関係、辞書、Qt を準備し、src で実行する。

```powershell
bazelisk test --config oss_windows -c dbg --test_output=errors //base:system_util_test //base:config_file_stream_test //base:process_mutex_test //ipc:ipc_path_manager_test
bazelisk build package --config oss_windows --config release_build
Get-FileHash .\bazel-bin\win32\installer\Mozc64.msi -Algorithm SHA256
```

[フォークの Actions](https://github.com/studiogadget/mozkey/actions) で初回有効化を確認する。push で CI for Windows が起動する。windows-2025 の prepare_daily_dictionary → build_x64 と test を個別に確認する。アップロード設定はファイル欠落時にも警告で済むため、対象 SHA の Run で Artifacts に Mozc64_x64.msi があり、展開後の Mozc64.msi が空でないことを確認する。出力元は src/bazel-bin/win32/installer/Mozc64.msi。別アーキテクチャを選ばない。

```powershell
gh run list -R studiogadget/mozkey -w windows.yaml -b custom/v1.4.0
$id = Read-Host '対象の Run ID'
gh run view $id -R studiogadget/mozkey --json headSha,jobs,url
gh run download $id -R studiogadget/mozkey -n Mozc64_x64.msi -D "dist/$id"
Get-FileHash "dist/$id/Mozc64.msi" -Algorithm SHA256
```

配布用の公式版と混ざらないよう Run ID と SHA を記録し、個人用 MSI として分離する。取得直後とインストール直前のハッシュを比較する。ZIP 全体のダイジェストは展開後の MSI と異なる。ハッシュだけで発行元は証明できない。

## 実機での比較と復旧

1. 公式 v1.4.0 x64 の MSI を確保する。辞書ツールから辞書をエクスポートし、設定を控える。Microsoft IME に切り替えてアプリを終了しサインアウト。再ログイン後、Mozkey が書き込んでいない状態で通常の `%USERPROFILE%\AppData\LocalLow\Mozc` 全体を隠しファイル、暗号鍵、学習 DB を含め非公開の別フォルダーにコピーする。リダイレクト時は実際の保存先を確認する。外部 TSV も別途保全する。バックアップは同じ Windows ユーザー用。
2. 公式版と検証版の各回で OS、Acrobat、pCloud、IME とエンジンの実バージョンを記録する。過去の Mozc-3.33.6153.100+25.0.oss での報告を v1.4.0 の結果に転記しない。保護モードを有効にした Acrobat を完全終了し、各ストレージに別々の新規テスト用フォルダーと同じ合成 PDF を用意する。
3. [Process Monitor](https://learn.microsoft.com/sysinternals/downloads/procmon) のイベントをクリアし、Path begins with で対象ディレクトリを指定する。プロセス名を限定せずファイル操作を採取する。Mozkey を選び Explorer から PDF を開き、採取を止める。CreateFile の Detail で Directory と Create/OpenIf、Result、時刻、PID、プロセス、Stack の TIP DLL 等を確認する。照会、失敗、既存フォルダーのオープンと新規作成を区別する。リネームや書込、隠しファイル、DB、.tmp、.lock、.ipc、ログも確認する。実パスや PML は公開しない。
4. Microsoft IME に切り替え、アプリを閉じる。installer_oss_64bit.wxs は同じ UpgradeCode の同一バージョンを更新対象に含むが、同一版 DLL が置換される保証はない。識別子やバージョンの設定は変更していない。確実に比較するには Windows の「インストールされているアプリ」で旧版をアンインストールし、プロファイルを削除せず再起動して検証版 MSI をインストールする。再起動またはサインアウト後、Mozkey を選択する。
5. Process Monitor の Load Image で実際の mozc_tip64.dll の場所を確認する。このとき PDF 用の Path フィルターを外す。検証 MSI の管理イメージを空の専用フォルダーに msiexec /a で展開し、該当 DLL とロード元ファイルの SHA-256 を Get-FileHash で照合する。製品の表示バージョンだけで判断しない。
6. 手順 2～3 を pCloud 仮想ドライブ、ローカル、Google ドライブで繰り返す。Microsoft IME でも比較する。PDF 横に Mozc や関連ファイルが生じず、通常アプリで日本語入力、変換、ライブ変換、設定の保存と再読込、辞書登録と再起動後の変換、学習、Zenz、サーバー再接続が動くか記録する。未再現なら原因確定とはしない。
7. 戻すときは新しいデータも別に保全し、手順 4 の検証版と公式版を入れ替える。公式版の DLL とデータを確認し、必要な場合だけ書込停止中に退避したデータを同じユーザーへ復元する。既存データを削除・上書きする前に別コピーを確保する。

## Codexへの指示

今後、例えばv1.5.0が公開された際には、Codexに以下のように依頼することもできる。

> docs/custom/MAINTENANCE.md を確認し、公式Mozkey v1.5.0をベースに個人利用版を作成してください。公式版で今回の不具合が修正済みか確認し、必要な場合のみ独自修正を再適用してください。GitHub ActionsでWindows x64用MSIを作成し、テスト結果と成果物を確認してください。
