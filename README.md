# Eufloria HD Patch

Language [[English](README.md) · [简体中文](README.zh-CN.md)]

[Download the patch](https://github.com/FoxSuzuran/Eufloria-HD-Patch/releases) · [Changelog](CHANGELOG.md) · [Report a bug](https://github.com/FoxSuzuran/Eufloria-HD-Patch/issues/new?template=bug-en.yml)

This fan-made patch for **Eufloria HD** on Steam sharpens text, seedlings, and asteroids at 2K (1440p) and 4K while preserving the game's soft glow and animations. Switch between English and Simplified Chinese in-game, or drag a box around multiple asteroids to send seedlings from all of them at once.

**This patch is still in testing.** Please [open an issue](https://github.com/FoxSuzuran/Eufloria-HD-Patch/issues/new/choose) if you find a bug or have a suggestion. [Pull requests](https://github.com/FoxSuzuran/Eufloria-HD-Patch/pulls) are welcome, including fixes to the translation and documentation.

| Offline installer | Mod Options at 4K |
| --- | --- |
| ![English installer with an example Steam folder](docs/images/installer-en.png) | ![Mod Options in English at 3840 × 2160](docs/images/panel-en.webp) |

## Install or update

For **Steam version 1.2.1.531** on Windows.

1. Close the game. If you use another translation or graphics mod, restore the original game files first.
2. Download `EufloriaHD-Patch-<version>.zip` from **Releases**, extract it, and open `EufloriaHD-Patch.exe`.
3. Confirm the folder containing `EufloriaHD.exe`. Select **Install patch** or **Update patch**. The installer processes artwork locally and shows progress. You can cancel while it generates files.
4. Select **Launch game**. The game starts in Simplified Chinese if your Windows display language is Chinese, and in English otherwise. Choose **Mod Options → Language** (**Mod 选项 → 语言**) to save a different preference. The installer has its own language setting.

The installer includes the Chinese characters used by the patch and generates all artwork offline. Updates reuse unchanged assets. Choose **… → Full rebuild** to regenerate everything.

## In the game

Open **Mod Options** from the title screen or press **Esc** during a level and open it from the pause menu. Use the arrows beside each setting or the arrow keys on your keyboard.

| Setting | How it works |
| --- | --- |
| Language | Text switches immediately. The **OK** and **All** buttons update the next time a level loads. The translation covers 588 entries, including 25 story levels and 8 skirmishes. |
| Display mode and resolution | Choose a window size or use borderless fullscreen at the desktop resolution. For 4K fullscreen, set the desktop to 3840 × 2160. |
| Quality | Auto chooses anti-aliasing based on resolution. High requests 2× MSAA and Ultra requests 4×. Restart the game after changing this setting. |
| Pointer | **F8** cycles through the Windows pointer, the in-game theme and a high-contrast arrow. |
| Quick send | Drag to a target and release to send. Hold **Alt** to choose how many seedlings to send. |
| Box selection | Drag from empty space. Green rings mark visible asteroids with your seedlings, regardless of who owns the asteroid. Release and click a destination. Hold **Shift** or press **B** to start over an asteroid. Right-click or press **Esc** to cancel. |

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

The first build downloads pinned versions of SDL, FreeType, ncnn, Real-ESRGAN and Noto Sans SC into `.work`. Python, Pillow and fontTools prepare the translation, graphics and font subsets. The player runs a native 64-bit executable with an embedded 32-bit SDL component. The ZIP and EXE appear in `release`.

Run `patch/test_release.py` without `--smoke` to test a full install, incremental updates and restoration in a temporary folder. This test needs a supported Steam installation or its original backup. Edit [the translation table](patch/zh-CN.tsv) using the [translation notes](patch/翻译说明.md).

For automated installs, use `install`, `rebuild`, `restore` or `recover`. The installer exits with code 0 on success and writes UTF-8 output to the optional log.

```powershell
$job = Start-Process -Wait -PassThru -WindowStyle Hidden -FilePath .\release\EufloriaHD-Patch.exe -ArgumentList 'install --game "C:\SteamLibrary\steamapps\common\Eufloria HD" --log install.log'
$job.ExitCode
```

## Releases and licensing

- Update `VERSION` and the top entry in [CHANGELOG.md](CHANGELOG.md) together.

- [GitHub Actions](.github/workflows/windows.yml) builds and tests the installer on pushes, pull requests, and manual runs. Pushing a tag that matches `VERSION` automatically publishes the ZIP and release notes.

- The original patch code is licensed under [MIT](LICENSE). Eufloria HD and its assets belong to their respective owners.

- The installer generates high-resolution assets from your local game files. The release includes license notices for SDL, FreeType, ncnn, Real-ESRGAN, the LLVM-MinGW runtime and [Noto Sans SC](patch/NotoSansSC-OFL.txt).

## AI involvement

GPT 6.3 Astra helped write and debug the patch, translate the game into Simplified Chinese, and draft the documentation.