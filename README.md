<p align="center">
  <img src="BongoCat.gif" width="480" height="136" alt="BongoCat drumming on the taskbar">
</p>

# 🐾 BongoCat

**A tiny Windows desktop pet that drums its paws on every key press and mouse click.**

## ✨ Features

- **Every key press and mouse click** drums the paws; six skins that unlock as you drum.
- **Always on top, never steals focus**, appears on the taskbar; drag it anywhere and it remembers.
- **Starts with Windows** on first launch and hides during fullscreen games and video.
- **Six UI languages**: English, Chinese, Spanish, Portuguese, Russian and Japanese.
- **No telemetry, no analytics, no network access** — counts presses, never which keys.

## 📋 Requirements

- **Windows 10** version 1809 or newer, or **Windows 11**, **x64**.
- **Administrator rights** to install; BongoCat itself runs as a standard user.
- **To build:** Visual Studio 2026, Windows SDK 10.0.26100.0, C++20.
- **To package:** NSIS 3.13.

## 📥 Install

Run [`BongoCatSetup.exe`](../../releases/latest). Windows SmartScreen may warn that the publisher is unknown; choose **More info → Run anyway** and approve the UAC prompt.

> [!WARNING]
> The installer writes to Program Files and trusts a local code-signing certificate. The certificate is required for `uiAccess`, which Windows grants only to signed binaries in a trusted location. Uninstalling removes the certificate.

## 🖱️ Usage

Left-click the tray icon to show or hide the cat; right-click it to open the menu, where you can change skins, toggle autostart, or exit.

## 🗑️ Uninstall

Open **Settings → Apps → BongoCat** and approve the **UAC** prompt; this also removes the app's settings and autostart entries.

## 🛠️ Build

```bat
msbuild BongoCat.slnx /p:Configuration=Debug /p:Platform=x64
```

## 🧪 Tests

```bat
vstest.console.exe x64\Debug\BongoCatUnitTest.dll /Platform:x64
```

## 📦 Package

```powershell
installer\package.ps1
```

## 📄 License

The source code is [MIT](LICENSE)-licensed.

The skins are based on the artwork of @IroxGames, @StrayRogue and @DitzyFlama.
