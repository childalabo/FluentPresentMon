# FluentPresentMon(外部フレーム生成対応版)

ゲームのFPSやフレーム間隔を計測し、オーバーレイ表示やCSV記録ができるWindows用ツールです。

[Intel PresentMon](https://github.com/GameTechDev/PresentMon) をWinUI 3の画面に置き換えた [millfi/FluentPresentMon](https://github.com/millfi/FluentPresentMon) をもとにしています。このフォークの目的は、**Lossless Scalingなどの外部フレーム生成を使ったときに、生成後のFPSも計測できるようにすること**です。

外部フレーム生成ツールは、生成したフレームをゲームではなく自分のウィンドウに出力します。そのためゲームだけを計測しても、生成前のFPSしか分かりません。このフォークは、ゲームを覆っているウィンドウのプロセスも同時に計測します。

## フォーク元からの主な変更

- フレーム生成後のFPS、フレーム間隔、表示までの時間を計測
- Lossless ScalingのDXGI/WGCキャプチャ中に、値が欠けたり0になったりする問題を修正
- 表示されなかったフレームを含めて計算し、Display FPSが高めに出ていた問題を修正
- NVIDIA GPUで表示時刻が約430秒ずれ、Display FPSが崩れる問題を修正
- キャプチャ方式に合わせて、オーバーレイの重なり順を調整
- オーバーレイのGPU優先度を切り替える設定を追加
- 画面の日本語表示を修正し、表示言語の設定を追加

## 起動

ビルド方法は [BUILDING.ja.md](BUILDING.ja.md) を参照してください。普段使いには、署名なしのReleaseビルドが手軽です。

```powershell
.\Tools\build-capture-app.ps1 -Configuration Release -UnsignedRelease
```

インストールせずに使う場合は、次のように起動します。`PresentMon.exe` をオプションなしで開くと、起動せずに終了します。

```powershell
Push-Location build\Release
.\PresentMon.exe --svc-as-child --files-working --middleware-dll-path .\PresentMonAPI2.dll
Pop-Location
```

同じオプションを付けたショートカットを作れば、ダブルクリックでも起動できます。その場合は、作業フォルダーを `build\Release` にしてください。

計測には、Windowsの「Performance Log Users」グループへの参加が必要です。追加の手順は [README.md](README.md#user-access-denied) にあります。

## フレーム生成後の値を見る

ゲームを対象アプリケーションに選び、フレーム生成を開始すると、オーバーレイに生成後のFPSが表示されます。フレーム生成を使っていないときは `-` になります。不要な場合は、設定の「オーバーレイ」で「フレーム生成後のFPS」をオフにしてください。

カスタムオーバーレイでは、「構成」のメトリック欄に `FG` と入力すると、次の指標を選べます。

| 指標 | 内容 |
|---|---|
| FG FPS-Presents | フレーム生成ツールが出力したFPS |
| FG FPS-Display | 実際に画面へ表示されたFPS |
| FG FrameTime-Presents | フレームを出力する間隔 |
| FG FrameTime-Display | 画面に表示される間隔 |
| FG Ms Until Displayed | 出力してから表示されるまでの時間 |

どれも、実フレームと生成フレームを合わせた値です。

### 計測できないもの

- **生成フレームだけの値**:Lossless Scalingの出力には、実フレームと生成フレームを区別する情報がありません。
- **フレーム生成を含むクリックレイテンシ**:クリックはゲーム側のフレームに記録されるため、生成と表示待ちの時間が含まれません。

動作はLossless Scalingで確認しています。

## CSVに記録する(CLI)

コンソール版を使うと、オーバーレイなしで記録できます。オーバーレイの表示中に使うこともできます。コンソール版は `PresentMon\ConsoleApplication.sln` からビルドします。実行ファイル名のバージョン部分は、ビルドによって変わります。

次の例では、ゲームとLossless Scalingを同時に60秒間記録します。

```powershell
.\build\Release\PresentMon-2.6.0-x64.exe --process_name Game.exe --process_name LosslessScaling.exe --output_file log.csv --timed 60 --terminate_after_timed --stop_existing_session
```

実行中に表示される値は、終了すると消えます。記録は `--output_file` に指定したファイルに残ります。

Lossless Scalingのキャプチャ方式は、`LosslessScaling.exe` の行の `PresentRuntime` 列で見分けられます。`DXGI` だけならDXGIキャプチャ、`Other` も含まれていればWGCキャプチャです。

すべてのオプションと列の説明は [README-ConsoleApplication.md](README-ConsoleApplication.md) にあります。

## 設定

| 設定 | 場所 | 内容 |
|---|---|---|
| 高いGPU優先度 | 設定 > オーバーレイ | GPUの負荷が高いときも、オーバーレイの更新を遅れにくくします。計測の精度には影響しません。 |
| フレーム生成後のFPS | 設定 > オーバーレイ | 生成後のFPSを自動で表示します。 |
| 表示言語 | 設定 > その他 | 日本語、英語、システムの既定から選びます。 |

GPU優先度を変えるのは、オーバーレイを描画する `PresentMon.exe` だけです。コンソール版はGPU優先度を変更しません。

## 困ったとき

### すべての値が0になる

途中で強制終了した計測のセッションが残っている可能性があります。コンソール版を途中で閉じた場合は、次のコマンドで残ったセッションを止めてください。

```powershell
.\build\Release\PresentMon-2.6.0-x64.exe --terminate_existing_session
```

記録を途中でやめるときは、ウィンドウを閉じずに `Ctrl+C` で終了すると残りません。

### Lossless ScalingのCapture FPSが少し高い

オーバーレイの描画もキャプチャに含まれるためです。設定の「オーバーレイ」で描画レートを下げると、差が小さくなります。

## ライセンス

フォーク元と同じMITライセンスです。全文は [README.md](README.md#license) にあります。
