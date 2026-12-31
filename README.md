# Make-Kit -V0.0.1

次世代のMakefile...........かもしれないね

## このプロジェクトとは

これはMakefile使いにくすぎるだろ!?の学生のぐちから始まった制作です。

いわば学生のおもちゃです。

## Make-Kit実行方法

| プラットフォーム | ビルド方法 | 動作確認 |
| --- | --- | --- |
| windows | ./mk.exe | 完璧 |
| Linux | ./mk | 未テスト |
| mac | 未対応 | 未テスト |

## PATHへの追加

Make-Kitをユーザー専用の場所にインストールしてPATHに追加します。指定したディレクトリに
`mk`（Windowsでは`mk.exe`）があればそこからコピーし、なければ`mk_setup.py`で自動インストールします。
`src/kit`のテンプレートも実行ファイルの隣へコピーします。
インストール先はWindowsでは`%LOCALAPPDATA%\Make-Kit\bin`、Linuxでは`~/.local/bin`です。
プロジェクトフォルダを削除しても、インストールした`mk`とPATH設定は残ります。
WindowsではPATH反映のためVS Codeを再起動してください。現在のPowerShellだけで反映する場合は
`$env:Path += ";$env:LOCALAPPDATA\Make-Kit\bin"`を実行します。

```bash
python Path_setup.py C:\path\to\Make-Kit
```

ディレクトリを省略すると、カレントディレクトリから`mk`を探します。

## コマンド

```text
mk -v                 バージョン表示
mk --help             ヘルプ表示
mk update             最新リリースへの更新（Windows）
mk kit list           利用可能なテンプレート一覧
mk Python kit MyApp   Pythonプロジェクト作成
mk C# kit MyApp       C#プロジェクト作成
mk Rust kit MyApp     Rustプロジェクト作成
```

C、C++テンプレートも引き続き利用できます。各テンプレートの`mkfile`からビルド・実行できます。
`mk update`はGitHub Releasesの最新`mk.exe`をダウンロードし、実行終了後に既存ファイルを退避して置き換えます。
更新が完了するとWindowsのポップアップが表示されます。

