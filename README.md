# Eufloria HD Patch

[简体中文](README.zh-CN.md) · [Download builds](https://github.com/FoxSuzuran/Eufloria-HD-Patch/releases) · [Changelog](CHANGELOG.md)

A fan-made patch for the Windows Steam edition of **Eufloria HD**. It brings sharper text and artwork to 1440p and 4K displays, adds Simplified Chinese, and lets you send seedlings from several asteroids at once.

| Offline installer | Mod Options at 4K |
| --- | --- |
| ![English installer with an example Steam folder](docs/images/installer-en.png) | ![Mod Options in English at 3840 × 2160](docs/images/panel-en.webp) |

## Install or update

You need **Windows 10 or 11 x64** and the **Steam 1.2.1.531** build of `EufloriaHD.exe`. Allow 384 MiB of free space in a writable game folder. The patch uses an 8192-pixel-wide texture, Segoe UI, and either Noto Sans SC or Microsoft YaHei. If Chinese fonts are missing, install the Simplified Chinese supplemental fonts in Windows.

1. Close the game. If you use another translation or graphics mod, restore the original game files first.
2. Download `EufloriaHD-Patch-<version>.zip` from **Releases**, extract it, and open `EufloriaHD-Patch.exe`.
3. Confirm the folder containing `EufloriaHD.exe`. Select **Install patch** or **Update patch**. The installer processes artwork locally and shows progress. You can cancel while it generates files.
4. Select **Launch game**. To play in English, open **Mod 选项** just above Quit and switch **语言** to **English**. The installer and game have independent language settings.

The first install generates a complete set of assets. Later updates reuse unchanged groups. Choose **… → Full rebuild** to regenerate everything. The installer works offline.

## In the game

Open **Mod Options** from the title screen or press **Esc** during a level and open it from the pause menu. Use the arrows beside each setting or the arrow keys on your keyboard.

| Setting | How it works |
| --- | --- |
| Language | Switch between English and Simplified Chinese immediately. The translation covers 588 entries, including 25 story levels and 8 skirmishes. |
| Display mode and resolution | Choose a window size or use borderless fullscreen at the desktop resolution. For 4K fullscreen, set the desktop to 3840 × 2160. |
| Quality | Auto chooses anti-aliasing based on resolution. High requests 2× MSAA and Ultra requests 4×. Restart the game after changing this setting. |
| Pointer | **F8** cycles through the Windows pointer, the in-game theme and a high-contrast arrow. |
| Quick send | Drag to a target and release to send. Hold **Alt** to choose how many seedlings to send. |
| Box selection | Drag from empty space, release, then select a destination. Hold **Shift** or press **B** to start over an asteroid. Right-click or press **Esc** to cancel. |

## Restore or recover

Keep `EufloriaHD.Patch.backup` and `EufloriaHD.Patch.txt` in the game folder. Close the game and select **Restore** to put back the original files. The backup and `EufloriaHD.Patch.ini` preferences stay in place. If Windows interrupted file replacement, reopen the installer and choose **Recover files** before installing again.

If a file has been edited since installation, save your edits elsewhere before restoring. With a damaged backup, save any other mods separately and use Steam's file verification to recover the game.

## Build from source

Use Windows x64, PowerShell 7, CPython 3.12 x64 and LLVM-MinGW with both x86 and x64 tools. Put the toolchain's `bin` folder on `PATH`. The build also detects the WinGet installation of LLVM-MinGW. Run these commands from the repository root.

```powershell
py -3.12 -m venv .work/pack-env
./.work/pack-env/Scripts/python.exe -m pip install -r patch/requirements.txt
./patch/package.ps1
./.work/pack-env/Scripts/python.exe patch/test_release.py --smoke
```

The first build fetches pinned SDL, FreeType, ncnn and Real-ESRGAN inputs into `.work`. Python and Pillow prepare the translation, original interface graphics and build resources. The player runs a native 64-bit executable with an embedded 32-bit SDL component. The ZIP and EXE appear in `release`.

Run `patch/test_release.py` without `--smoke` to test a full install, incremental updates and restoration in a temporary folder. This test needs a supported Steam installation or its original backup. Edit [the translation table](patch/zh-CN.tsv) using the [translation notes](patch/翻译说明.md).

For automated installs, use `install`, `rebuild`, `restore` or `recover`. The installer exits with code 0 on success and writes UTF-8 output to the optional log.

```powershell
$job = Start-Process -Wait -PassThru -WindowStyle Hidden -FilePath .\release\EufloriaHD-Patch.exe -ArgumentList 'install --game "C:\SteamLibrary\steamapps\common\Eufloria HD" --log install.log'
$job.ExitCode
```

## Releases and licensing

Update `VERSION` and the first entry in [CHANGELOG.md](CHANGELOG.md) together. Pushes, pull requests and manual runs build and test a Windows package. Tags matching `VERSION` publish the ZIP and release notes. Development tags such as `v0.1.0` are marked as pre-releases by [GitHub Actions](.github/workflows/windows.yml).

Original patch code is licensed under [MIT](LICENSE). Eufloria HD and its assets belong to their respective owners. The installer builds game-specific assets from the player's copy. The release includes third-party notices for SDL, FreeType, ncnn, Real-ESRGAN and the LLVM-MinGW runtime.
