<div align="center">

<img src="tools/paket/symbol.svg" width="150" alt="Treasure map with a red cross">

# Zack & Wiki Recomp

**Quest for Barbaros' Treasure, running natively on PC.**<br>
Not an emulator: the code of the Wii game is translated into a real PC program.

![Windows](https://img.shields.io/badge/Windows-10_|_11-5a2f12)
![Linux](https://img.shields.io/badge/Linux-AppImage-5a2f12)
![Steam Deck](https://img.shields.io/badge/Steam_Deck-planned-a86a2c)
![License](https://img.shields.io/badge/License-GPL--3.0-c4251a)

### ⬇️ [Windows (ZIP)](https://github.com/Taktloss/ZackWickiRecomp/releases/latest/download/ZackWiki-Windows.zip) · [Linux and Steam Deck (AppImage)](https://github.com/Taktloss/ZackWickiRecomp/releases/latest/download/ZackWiki-x86_64.AppImage)

[All releases](https://github.com/Taktloss/ZackWickiRecomp/releases) · [Get started](#get-started) · [Controls](#controls) · [Mods and HD](#mods-and-hd-textures) · [Status](#status) · [Build it yourself](#build-it-yourself)

</div>

> [!IMPORTANT]
> **Nothing from the game is included**, neither game data nor translated game code, and no Wii keys either. You need your own disc of
> *Zack & Wiki: Quest for Barbaros' Treasure* for the Wii, **European version** (`RTZP08`, revision 0). Other versions are rejected.

## Features

| Feature | What you get |
|---|---|
| 🎯 **Point, don't flail** | Play with mouse and keyboard or a gamepad, every key can be changed |
| 🖼️ **Sharp picture** | Higher resolution, anti-aliasing (SMAA), FSR 1, 16:9, 21:9 and 4:3 |
| ⚡ **Smooth** | In-between frames up to your screen's refresh rate, at the original game speed |
| 🧭 **Matching hints** | The help pictures show your own keys instead of the Wii Remote |
| 🏴‍☠️ **Its own menu** | Pirate look or plain, works with mouse, keyboard and gamepad |
| 🧩 **Mods** | Switch them on and off in the menu, plus HD textures made from your own disc |
| 🌍 **Five languages** | English, German, French, Italian, Spanish |

## Get started

<img src="docs/images/setup.png" align="right" width="430" alt="Start window during the first setup">

1. **Download** [the latest release](https://github.com/Taktloss/ZackWickiRecomp/releases/latest). Windows: extract the whole ZIP and start `ZackWiki.exe`. Linux: make the AppImage executable and start it.
2. **Choose where the game goes.** The usual folder is preselected, an SD card or another drive works too.
3. **Choose your disc** or drop it onto the window: RVZ, WIA, NKit or an extracted folder.
   ISO, WBFS, CISO, GCZ and NFS are encrypted: convert them to RVZ in Dolphin, or put your own Wii key file next to them.
4. **Wait a moment.** The game is built on your computer, without internet. After that it starts right away.

Building takes roughly one to ten minutes and needs 6 GB of space.

Requirements, Steam Deck steps and folders are in the [player guide](tools/paket/anleitung/README.txt).
The guide, the start window and the game come in English, German, French, Italian and Spanish.
You can also [build it yourself](#build-it-yourself).

<br clear="right">

> [!WARNING]
> The finished game contains parts of your disc. Please do not share it.

## Controls

<div align="center">
<img src="docs/images/controls-mouse.png" width="400" alt="Hint board for the mouse"> <img src="docs/images/controls-gamepad.png" width="400" alt="Hint board for the gamepad">
</div>

Open the menu with **F10** or by pressing both sticks. It offers two layouts, and every key can be changed.

| | Layout “Pull with A” | Layout “Move key” | Gamepad (both) |
|---|---|---|---|
| **Point, A, B** | mouse, left, right | mouse, left, right | left stick, A, RT |
| **Swing** | hold left and pull | hold middle or Ctrl, pull fast | right stick |
| **Tilt** | hold Ctrl, move the mouse | hold middle or Ctrl, pull slowly | hold L3 or LT, stick |
| **Turn** | mouse wheel | Q and E, mouse wheel | like tilt, sideways |
| **Shake** | E | Shift | B |

All gestures in detail: [GESTEN.md](GESTEN.md) (German). A real Wii Remote is supported in theory, but has not been tested yet.

## Mods and HD textures

Every mod is a folder in `mods`, switched on and off under F10 → MODS. The packages keep `mods` next to the save data, a build from source uses `work/mods`.

| Folder | Contents | Takes effect |
|---|---|---|
| `mods/NAME/textures/` | replacement textures as DDS or PNG, named as in Dolphin | immediately |
| `mods/NAME/files/` | files in the same place as on the disc | at the next start |
| `mods/NAME/riivolution/` | Riivolution packages (`*.xml`) | at the next start |

<details>
<summary><b>Make HD textures from your own disc</b></summary>

<br>

Four times the resolution with the AI model Real-ESRGAN, on your own computer. This takes about 10 minutes and 5 GB.
You need a build from source, the Flatpak app [Upscaler](https://flathub.org/apps/io.gitlab.theevilskeleton.Upscaler),
g++, and Python with numpy, Pillow and xxhash:

```bash
python3 tools/hd_texturen.py
```

The pack looks best at a resolution of 2x or more (F10 → PICTURE). The result is game content and must not be shared.

</details>

## Status

| Area | Status |
|---|---|
| ✅ Playable | From the title through the first levels. Played to the end: 1/1, 1/2, 2/0, 2/1, 2/2, 2/4, 2/5 and 3/0 (3/0 with test commands) |
| 🟡 Tried out | The other levels load and run, up to the credits. Whether every puzzle there can be solved has not been checked yet |
| 🟡 Windows | Runs under Wine up to the title screen, not yet tested on real Windows |
| ⬜ Steam Deck | Controls and package are prepared, not yet tested on the device |

Full details with all measurements: [STATUS.md](STATUS.md) (German).

## Build it yourself

On Linux, with your own disc:

```bash
./einrichten.sh
```

The script lists missing programs with the command to install them, asks for your disc and builds the game. It installs nothing on your system.
You need internet for the sources and about 8 GB of space. If it stops, running it again continues where it left off. Then play:

```bash
tools/run_game.sh
```

<details>
<summary><b>Build the AppImage and the Windows ZIP</b></summary>

<br>

Both scripts run on Linux and check at the end that no game code is in the package. The requirements are listed at the top of each script,
the result is in `work/paket`. Run `tools/build_game.sh` once before.

```bash
tools/paket/linux.sh
```

```bash
tools/paket/windows.sh
```

</details>

<details>
<summary><b>How does it work?</b></summary>

<br>

```mermaid
flowchart LR
    A[Your own disc] --> B[Translator]
    B -->|PowerPC to C++| C[Compiler]
    L[Runtime: graphics, sound, input] --> C
    C --> D[Native PC program]
```

The translator turns the game's 13,512 functions into C++ code. The runtime replaces the parts of the Wii: graphics, sound, memory and the remote.

</details>

## More

The project documents are in German: [Plan](PLAN.md) · [Decisions](DECISIONS.md) · [Stubs](STUBS.md) · [Third-party parts](THIRD_PARTY.md)

## License and thanks

[GPL-3.0](LICENSE). Based on [Wiicompiled](https://github.com/patchzyy/Wiicompiled), with graphics through Aurora and Dawn.
All other projects are listed in [THIRD_PARTY.md](THIRD_PARTY.md).

A fan project, not affiliated with Capcom or Nintendo. *Zack & Wiki* and all game content belong to their respective owners.
