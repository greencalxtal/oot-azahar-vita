# Ocarina of Time 3D for the PS Vita (on Azahar)

![LiveArea](src/citra_vita/sce_sys_oot3d/livearea/contents/bg.png)

A fork of [Grarak's Azahar port to the PS Vita](https://github.com/Grarak/azahar) with an
"OoT3D edition": a VPK of its own that boots *The Legend of Zelda: Ocarina of Time 3D* straight
from **your** `.cia`. There is no game list, no manual decryption and no `aes_keys.txt`, and the
single-screen layout is already set up.

This repository contains **no game, no keys and no mod**: you need your own copy of OoT3D.
The European (`0004000000033600`), American (`0004000000033500`) and Japanese
(`0004000000033400`) releases all work, with or without the mod. Tested on the console with the
European Rev 1 release.

## What it does

- **Direct boot**: opening the *Ocarina of Time 3D* bubble loads the game, and quitting the
  game closes the app.
- **Your `.cia` as it is**: encrypted or decrypted, from the eShop or modified by you. The first
  time, the app decrypts it with the emulator's built-in keys and caches the result (a few
  minutes, with a progress bar). After that the game starts at once. Replace the CIA and the app
  notices and prepares the new one. The CIA itself is never modified.
- **Single screen, full screen, sharp**: the first time, the layout is set to one screen, the
  right stick to the C-stick, the picture stretched to the whole display (no black bars) and
  the internal resolution to 2x (800x480), with a smooth filter. The hidden bottom screen is
  not drawn, which saves GPU time. If an area runs slow, lower *Internal resolution* in Azahar's
  menu (PS button).
- **Single-screen mod (recommended, added by you)**:
  [OoT3D: Single Screen Experience](https://gamebanana.com/mods/695893) (by rlgcarrot) moves the
  bottom screen's HUD, items, gear and map to the top screen, with no touch screen needed, adds
  an HD font and can run the game at 60 fps. Its license does not allow us to ship it, so you
  download it yourself: see [The single-screen mod](#the-single-screen-mod).

## Installation

### 1. Requirements

- A PS Vita on firmware **3.60, 3.65, 3.68 or 3.73** with HENkaku (same as upstream Azahar).
- VitaShell to install the VPK.
- Your Ocarina of Time 3D `.cia`, and about 500 MiB free on `ux0:` for the decrypted copy.

### 2. Get the VPK

Download `OoT3D-Azahar.vpk` from the [releases](https://github.com/greencalxtal/oot-azahar-vita/releases).
Its title ID is `AZOT00001`, and it keeps all its data in `ux0:data/oot-azahar-vita/`, so it
installs next to a regular Azahar without touching its games, saves or settings.

You can also [build it yourself](#building).

### 3. Copy the files to the Vita

1. Install `OoT3D-Azahar.vpk` with VitaShell.
2. Copy your `.cia` to **`ux0:data/oot-azahar-vita/`** (create the folder if it is not there
   yet; the app creates it on its first start). If there are several, the most recently
   modified one is used.
3. Recommended: download the single-screen mod's zip and copy it, still zipped, next to the
   `.cia` (see [The single-screen mod](#the-single-screen-mod)).
4. If you use an overclocking plugin, set the CPU to 500 MHz (same as upstream Azahar).

### 4. Play

Open the *Ocarina of Time 3D* bubble. The first time, "decrypting… MiB" shows for a few
minutes, and then the game starts. The PS button opens Azahar's menu (layout, controls,
save states and so on).

## The single-screen mod

Without a mod, the game plays on the top screen only, and whatever OoT3D shows on the bottom
screen (items, map, gear) is hidden. [OoT3D: Single Screen Experience](https://gamebanana.com/mods/695893)
(SSE, by rlgcarrot) fixes that: the HUD and menus move to the top screen and everything works
with buttons.

### Why it is not included

SSE is licensed under
[CC BY-NC-ND 4.0](https://creativecommons.org/licenses/by-nc-nd/4.0/): it may be downloaded and
installed freely, but redistributing it (for example inside this VPK) or sharing a modified
version needs its author's permission. So neither this repository nor the release VPK contains
it: you download it yourself and drop the zip next to your `.cia`, and the app does the rest.

### Steps

1. Open the [mod's page](https://gamebanana.com/mods/695893) in a browser and download it
   (*Manual Download*). You get a zip such as `singlescreen_322.zip`. Version 3.2.2 is the one
   tested here.
2. Copy the zip, **as it is (do not unzip it)**, to `ux0:data/oot-azahar-vita/`, next to your
   `.cia`:

   ```text
   ux0:data/oot-azahar-vita/
   ├── <your game>.cia
   └── singlescreen_322.zip
   ```

3. Start the game. The first time, "Installing the mod..." shows for a few seconds: the app
   takes the folder for your game's region (Europe, America or Japan) out of the zip and leaves
   the rest. With the mod working, the HUD looks like the N64 one, and START opens a
   full-screen pause menu (items, gear and map; L/R switch tabs).
4. Optional: in the pause menu, press B and choose *Mod Options* to configure the mod (move
   with the left stick, L/R switch tabs). Its 60 fps option runs at a full 60 fps in most areas
   at the default 2x resolution.

- **Update the mod**: put the new version's zip there (and delete the old one). The newest zip
  is used, and the app installs it again on the next start.
- **Play without the mod**: delete the zip, or set `OOT_MODS=0` in `env.txt`.
- **Install it by hand instead**: unzip it, and copy
  `SingleScreen_<version>/<EUR, USA or JPN>/Emulator/load/mods/<title ID>/` to
  `ux0:data/oot-azahar-vita/load/mods/`, so that you end up with
  `ux0:data/oot-azahar-vita/load/mods/0004000000033600/exefs/code.ips` (for Europe). A folder
  you copied yourself is never touched, and takes the place of the zip.

## Optional settings

Create `ux0:data/oot-azahar-vita/env.txt` with `KEY=VALUE` lines (`#` starts a comment). Without the file,
the defaults apply:

| Key | Default | What it does |
|---|---|---|
| `OOT_HIDEBOTTOM` | `1` | `0` draws the hidden bottom screen again, in case a graphical effect is missing. |
| `OOT_MODS` | `1` | `0` removes the mod the app installed (from the zip or the VPK), to play without it. A mod folder you copied yourself is left alone. |
| `OOT_DEFAULTS` | `1` | `0` skips the first-run single-screen settings. |
| `OOT_COMPRESS` | `0` | `1` keeps the cache compressed: less space, slower reads. |
| `OOT_AUTOQUIT` | `0` | Testing: `N` quits the game after N seconds, as the menu's *Quit game* does. |

## Paths on the Vita

Everything is in `ux0:data/oot-azahar-vita/`, apart from a regular Azahar's
`ux0:data/azahar/`:

- your `.cia`, the mod's zip, `env.txt` and an optional `aes_keys.txt`;
- `decrypted/`: the decrypted copy of the game (it can be deleted, and is made again);
- the emulator's own folders: saves (`sdmc/`), `settings.txt`, shader cache (`shaders/`), mods
  (`load/mods/`), the log (`log/azahar_log.txt`) and crash reports (`crashes/`).

## Troubleshooting

- **"No game in ux0:data/oot-azahar-vita/"**: there is no `.cia` there. Watch out for
  extensions like `.cia.txt`.
- **Decryption fails**: the CIA is incomplete or damaged. The emulator's keys work for normal
  CIAs. If yours needs others, put your `aes_keys.txt` in `ux0:data/oot-azahar-vita/`, and its keys are
  used instead of the built-in ones.
- **The mod does not load** (the HUD looks like the 3DS one): check that the zip is the mod's
  own download, still zipped, directly in `ux0:data/oot-azahar-vita/` (not `.zip.zip`). If you
  copied a mod folder by hand, the app uses that one instead: check that its name is your
  game's title ID and that `exefs/code.ips` is directly inside it, or delete it to use the zip.
- **Graphical glitches**: try `OOT_HIDEBOTTOM=0` in `env.txt`.
- **Crashes**: open an issue with the log (`ux0:data/oot-azahar-vita/log/azahar_log.txt`) and
  the `ux0:data/oot-azahar-vita/crashes/crash-….zip` that the crash notice names.

## Building

You need [VitaSDK](https://vitasdk.org), **clang 21** (not 22 or later), `lld`, `ninja` and
`cmake`. Toolchain details are in [docs/building.md](docs/building.md).

```bash
git clone --recursive https://github.com/greencalxtal/oot-azahar-vita.git
cd oot-azahar-vita
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_TOOLCHAIN_FILE=CMakeModules/toolchain-vita-clang.cmake
ninja -C build src/citra_vita/citra_vita_oot3d.vpk-vpk
```

The result is `build/src/citra_vita/citra_vita_oot3d.vpk`. No game or `.cia` is needed to build
it: the app reads the CIA from the memory card when it runs.

For your own use only, the VPK can carry the mod. Add it to the VPK's zip under
`mods/<title ID>/` (`exefs/code.ips`, `exheader.bin`, `romfs/`), with a `mods/VERSION` file
naming its version. On start, the app copies it into place, and copies it again whenever that
version changes. Do not share a VPK built this way: SSE's license does not allow it.

## Changes from Grarak/azahar

- `src/core/file_sys/cia_decrypt.*`: encrypted CIA → decrypted CXI, streamed, checked against
  the NCCH hashes.
- `src/core/hw/aes/key.*`: `LoadBuiltInKeys()` and `LoadUserKeys()`.
- `src/citra_vita/oot3d_edition.*`: direct boot, cache, mod and first-run settings; the
  `citra_vita_oot3d.vpk-vpk` target.
- `src/citra_vita/data_dir.h`: one data folder per vpk (`ux0:data/oot-azahar-vita/` for the
  edition); the shared libraries' crash report and shader cache follow it.
- `src/citra_vita/sce_sys_oot3d/`: the bubble and LiveArea, made by
  `src/citra_vita/tools/oot3d_livearea.sh` from the images in `sce_sys_oot3d/src/`. To use
  others, replace them with yours under the same names and run it again.
- `src/video_core/renderer_sgxd/render_thread.*`: the hidden bottom screen is not drawn.
- `src/video_core/renderer_sgxd/sgxd_rasterizer.*`: with the widescreen hack, a quad from one
  side of the screen to the other (a fade, a letterbox bar) is stretched across the margins too.
- `vita_native/src/sgxd.c`: closing the app while it holds the GPU no longer hangs the console
  (the GPU is released as soon as the dying process's threads are suspended).
- `src/vita_compat/` and other changes so that it builds with older and newer VitaSDKs.

For everything else (native execution, sgxd, debugging), see the upstream port's documentation:
[native execution](docs/native-execution.md), [threads](docs/threads.md),
[sgxd](docs/sgxd/README.md) and [debugging](docs/debugging.md).

## Credits

- The Azahar team and Grarak, for the PS Vita port.
- rlgcarrot, for [OoT3D: Single Screen Experience](https://gamebanana.com/mods/695893)
  (CC BY-NC-ND 4.0, not included).
- vitaGL, Vita3K and VitaSDK.
- @TheIronUniverse, for upstream Azahar's LiveArea.
- The bubble and LiveArea images are Nintendo promotional art (*The Legend of Zelda* is a
  Nintendo trademark). This is a non-profit fan project, not affiliated with Nintendo.

License: GPL-2.0 or later, like Azahar ([license.txt](license.txt)).
