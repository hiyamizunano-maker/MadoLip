# MadoLip

Windows向けの軽量なVRMリップシンクアプリです。ゲーム配信中に、マイク音声だけでアバターの口を動かせます。カメラやブラウザは不要で、音声の解析はPC内で行います。

**作者 [@hiyamizunano-maker](https://github.com/hiyamizunano-maker)** ・ Windows 10 x64 ・ 無償テスト版

## ダウンロード

**[Windows用ZIPをダウンロード](https://github.com/hiyamizunano-maker/MadoLip/releases/latest/download/MadoLip-Windows-x64.zip)**　[リリース一覧](https://github.com/hiyamizunano-maker/MadoLip/releases)

1. ZIPをすべて展開し、書き込み可能なフォルダーで `MadoLip.exe` を起動します。
2. 「VRM を開く…」でモデルを選び、マイクを指定します。
3. 必要に応じて「送信する」をオンにし、OBSの「Spout2 Capture」で送信元「MadoLip」を選択します。合成は「Premultiplied Alpha」を使用します。

モデルとOBS、[Spout2プラグイン](https://github.com/Off-World-Live/obs-spout2-plugin/releases) は別途ご用意ください。音声はOBSで設定します。

## 主な機能

- VRM 0.x・1.0に対応し、登録した4枠から1体を読み込みます。
- あ・い・う・え・おの口形を音から推定します。まばたき、呼吸、髪の揺れを調整できます。
- 基本表情と自由表情はボタンやキーを押している間だけ有効です。初期設定は数字列とテンキーの1〜5、通常は0、自由表情はF1〜F6です。
- MToonの簡易陰影と輪郭線、ライト、丸型ワイプの背景色・縁を調整できます。
- Spout2で透過映像を送信します。15・30・60fpsから選べ、プレビューを隠しても送信できます。

[日本語の操作ガイド](GUIDE.md) ・ [ソースからのビルドとテスト](src/BUILD.md) ・ [第三者ライブラリの表記](ThirdPartyNotices.txt)

## 署名と確認方法

配布EXEには作者名の自己署名を付けています。公的な認証局による発行元の確認はなく、Windowsで警告が出る場合があります。配布元とリリースページのSHA-256を確認してください。証明書を信頼済みルートに追加する必要はありません。

PowerShellでダウンロード先を開き、次のコマンドでZIPのSHA-256を確認できます。

```powershell
Get-FileHash .\MadoLip-Windows-x64.zip -Algorithm SHA256
```

## 使用上の注意

Direct3D 11（Shader Model 5.0）対応のGPUが必要です。MToonと髪の動きは簡易実装で、対応していない表情や材質があります。モデルは利用権のある信頼できるものをお使いください。動作環境によって負荷が変わるため、本番前にテスト録画をおすすめします。

設定ファイル `MadoLip.json` にはモデルの保存場所が含まれます。公開や共有の際は除外してください。「他のアプリを操作中も有効」を使うと、ゲームやチャットの入力にも表情が反応します。


