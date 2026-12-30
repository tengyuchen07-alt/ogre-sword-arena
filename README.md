# OGRE 雙劍訓練場

## 執行環境

- Windows 64 位元、支援 OpenGL 的顯示卡
- Visual Studio 2026，安裝「使用 C++ 的桌面開發」及 Windows SDK
- CMake 4.2 以上
- OGRE 14.6.0 Windows x64 SDK，包含 OpenGL、STBI 和範例資源。請確認 SDK 內有 `Media\packs\Sinbad.zip`（Zi Ye，CC BY-SA 3.0）。

## 建置與啟動

1. 下載並解壓縮專案，將 OGRE SDK 放在 `C:\OgreSDK`。
2. 在專案根目錄執行 `Build.cmd`，等候 x64 Release 建置完成。
3. 執行 `Play.cmd`。遊戲會從 SDK 讀取角色和雙劍，請保留 SDK。

若 SDK 在其他位置，先在專案根目錄開啟 PowerShell，將下方路徑改成實際位置。

```powershell
cmake -S . -B smooth -A x64 -DSDK="D:/OgreSDK"
.\Build.cmd
.\Play.cmd
```

## 操作

按 F 或 G 揮砍，接著按空白鍵暫停、C 近看，再用 0 和 1 比較同一刀的凹痕。

| 按鍵 | 功能 |
| --- | --- |
| WASD | 移動 |
| 按住滑鼠右鍵拖曳 | 轉向、調整視角 |
| F / G | 垂直揮砍 / 水平揮砍 |
| 0 / 1 | 原始模式 / 改良模式（預設） |
| 空白鍵 | 暫停或繼續 |
| C | 切換球體特寫 |
| R | 重設角色與球體 |
| Esc | 離開 |

在 PowerShell 執行 `.\Play.cmd replay` 可回放上一次操作。每次正常啟動都會覆寫上次的回放紀錄。
