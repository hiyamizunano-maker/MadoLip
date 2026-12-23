# MadoLip ソース

配布されたexeを使う場合、ビルド作業は不要です。

- app.cpp はWin32 UI、設定保存、プレビューマウス操作、計測用エントリーポイントです。
- render.h はDirect3D 11、HLSL、WIC、SpoutDXの処理です。アルファ付きBGRA8へ一度描画してから、表示時だけ市松模様と合成します。
- model.h はバイナリglTFとVRM 0.x / 1.0拡張の読込、表情・骨格の処理です。
- audio.h はWaveInと16次LPCによるフォルマント近似、口形補間です。
- cgltf.h はcgltf v1.15、json.hpp はnlohmann/json v3.11.3です。ライセンスはcgltf.h末尾と配布フォルダーのライセンスファイルを参照してください。

## 再ビルド

src 内から build.cmd を実行します。MSVC 14.44.35207 x64、C++17、静的CRT。リポジトリの親ディレクトリに work を作成し、その中に次のSDKを展開してください。生成されるEXEには署名は付きません。

別PCで再構築するときは VS 2022 C++ の場所を build.cmd の V に指定し、次のパッケージを work に展開します。必要に応じて K と S を調整してください。

1. [Microsoft.Windows.SDK.CPP](https://www.nuget.org/packages/Microsoft.Windows.SDK.CPP/10.0.22621.2428)、[Microsoft.Windows.SDK.CPP.x64](https://www.nuget.org/packages/Microsoft.Windows.SDK.CPP.x64/10.0.22621.2428) を同じ work に展開。c 以下で Include、um、ucrt、bin を使用。
2. [Spout2 SDK binaries 2.007.018](https://github.com/leadedge/Spout2/releases/tag/2.007.018) の Spout-SDK-binaries を work に展開。MT版の静的ライブラリを使用。
3. build.cmd がコンパイル後に mt.exe で app.manifest を埋め込みます。共通コントロール6の指定が必要です。

## 合成試験の再現

コマンドプロンプトで src をカレントフォルダーにし、以下を1つずつ実行します。ログはカレントフォルダーに作成されます。テスト用GLBは三角形のデータで、人物モデルではありません。

```bat
start /wait "" ..\MadoLip.exe --check
type check.log
start /wait "" ..\MadoLip.exe --test
type test.log
```

--check は非表示UIの表情ボタン、円形透過、陰影、ライト方向・明るさ・影の濃さ、ワイプの背景と縁、輪郭線のオン／オフと補助線、髪の回転を確認します。--test は one.glb / zero.glb を交互に読み、合成音を解析し、MadoLip_Test の名前で10秒程度Spout送受信を行います。テスト時は通常のマイク入力やOBSを使いません。





