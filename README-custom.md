# SumatraPDF 改修版 (custom fork)

本家 [SumatraPDF](https://github.com/sumatrapdfreader/sumatrapdf) を、
オンライン日本語レッスンで画面共有しながら PDF 教材を見せる用途に合わせて改造したものです。

本家との違いだけをここにまとめています。それ以外は本家のままです。

## ライセンス

本家と同じ **GPLv3**（`ext/mupdf` 由来の部分は **AGPLv3**）です。
元の著作権表示・ライセンスはそのまま残しています。詳細は `COPYING` を参照してください。

## 変更点

### 1. タブバーの空き領域だけ背景色を変えられるようにした

タブが並んでいない右側の余白にだけ色を付けられる設定を追加しました。
本家の `ControlBackgroundColor` を変えるとツールバーやブックマーク欄まで色が変わってしまうため、
専用の設定項目を新設しています。

設定ファイルでの書き方:

```
Theme [
    Name = TeaLight
    TabBarBackgroundColor = #35a8a8
]
```

変更したファイル:

- `src/Settings.h`, `src/Settings.cpp` — `TabBarBackgroundColor` の追加
- `src/shared/Theme.h`, `src/shared/Theme.cpp` — `ThemeTabBarBackgroundColor()`
- `src/gui/GuiColors.h`, `src/gui/GuiColors.cpp` — 色トークン `kColTabBarBg`
- `src/DarkMode.cpp` — テーマ切り替え時の反映
- `src/gui/win/TabsCtrl.cpp` — 描画

### 2. フリーハンドのペンを、ボタンごとに色と太さを変えて描けるようにした

本家では、ペンの描画中プレビューが常に既定のインク色で表示され、
描き終わってから本来の色に変わっていました。
コマンド引数で指定した色・太さをプレビューにも反映するようにしています。

変更したファイル:

- `src/AnnotPlacement.cpp`

### 3. 半透明のインク注釈を乗算合成にした

蛍光ペンとして使ったとき、下の黒い文字が薄くならないようにしています。
不透明度が 1 未満のインク注釈のみ `FZ_BLEND_MULTIPLY` で描画し、
不透明なペンは従来どおり通常合成のままです。

変更したファイル:

- `ext/mupdf/source/pdf/pdf-appearance.c`

### 4. 「Discard changes」を「Don't Save」に変更

PowerPoint など一般的なアプリの終了ダイアログに表記を合わせました。

変更したファイル:

- `src/SumatraPDF.cpp`, `src/Toolbar.cpp`

### 5. サイドバーの幅を変える境界線の当たり判定を広げた

1 ピクセル程度しかなく掴みにくかったため、10 ピクセルに広げています。

変更したファイル:

- `src/shared/SidebarMetrics.h`

### 6. ブックマーク（目次）の表示・非表示ボタンをツールバーに置けるようにした

`ToolbarCustomLayout` で `CmdToggleBookmarks` を指定できるようにしました。

変更したファイル:

- `src/shared/ToolbarCommon.cpp`

### 7. タブを一覧にしまえるようにした（OneTab 風）

ツールバーの「OneTab」ボタンで、開いているタブをまとめて閉じて一覧にしまいます。
名前を押すと1つずつ、「すべて復元」でまとめて開き直せます。
一覧は設定ファイルに保存されるので、アプリを閉じても残ります。
ボタンは設定ファイルの `Shortcuts` に `Cmd = CmdOneTab` を書いて置いています。

変更したファイル:

- `src/OneTabList.h`（新規）, `src/HomePage.cpp`, `src/shared/HomePage.h` — 一覧画面
- `src/SumatraPDF.cpp`, `src/CommandPalette.cpp`, `src/shared/Commands.h`, `src/shared/Commands.cpp`,
  `src/shared/CommandAvailability.cpp`, `src/shared/MenuDefs.cpp`, `cmd/gen-commands.ts` — `CmdOneTab` の追加

### 8. ウィンドウの幅が狭くても、上の空き部分をつかんで動かせるようにした

メニューが幅いっぱいに広がると、つかむ場所がなくなり、右端のボタンも隠れていました。
幅が足りないときはメニューの間隔を詰め、つかむ場所を必ず残すようにしています。

変更したファイル:

- `src/Menu.cpp`, `src/Menu.h`, `src/SumatraPDF.cpp`

## ビルド方法

本家と同じです。Visual Studio 2022（C++ デスクトップ開発ワークロード）が必要です。

```
msbuild vs2022\SumatraPDF.sln /t:SumatraPDF-static /p:Configuration=Release /p:Platform=x64
```

出力先は `out\rel64\SumatraPDF-static.exe` です。

## 動作確認環境

- Windows 10 / 64bit
- Visual Studio 2022 Community (MSVC v143)

**Windows 11 では動作確認していません。** 他の環境での動作は未検証です。

## 注意

本家の開発版（master）をベースにしています。安定版ではありません。
注釈を既存の PDF に上書き保存せず、「別名で保存」を使うことを推奨します。
