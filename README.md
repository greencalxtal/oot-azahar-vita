# oot3d-azahar-vita

Ocarina of Time 3D for the PS Vita.

![LiveArea](src/citra_vita/sce_sys_oot3d/livearea/contents/bg.png)

A standalone VPK that runs *The Legend of Zelda: Ocarina of Time 3D* on the PS Vita, built on
[Grarak's Azahar port](https://github.com/Grarak/azahar). You put your `.cia` on the memory
card, open the bubble and play. No game list, no keys to dump, no manual decryption.

This repository has no game, no keys and no mod. You need your own copy of OoT3D (Europe, USA
or Japan; tested with the European Rev 1).

Made with heavy use of AI: most of the code, debugging and docs were written by Claude
(Anthropic's Claude Code), with me directing it and testing on my own Vita. See
[About AI use](#about-ai-use).

## You need

- A PS Vita on 3.60–3.73 with HENkaku, and VitaShell.
- Your OoT3D `.cia`, encrypted or not, and about 500 MiB free on `ux0:`.
- The [OoT3D: Single Screen Experience](https://gamebanana.com/mods/695893) mod by rlgcarrot.

The mod is not optional in practice. OoT3D keeps the items, map and gear on the 3DS touch
screen, and the Vita shows one screen at a time: without the mod you'd be swapping screens
every time you equip something or check the map. With it, everything moves to the top screen
and works with buttons, the HUD and font are sharper, and the game can run at 60 fps. Its license (CC BY-NC-ND 4.0) doesn't let us
ship it, so you download it yourself.

## Install

1. Download `oot3d-azahar-vita.vpk` from the
   [releases](https://github.com/greencalxtal/oot3d-azahar-vita/releases) and install it with
   VitaShell.
2. Download the mod from its [GameBanana page](https://gamebanana.com/mods/695893)
   (*Manual Download*). Don't unzip it.
3. Copy the `.cia` and the mod's zip to `ux0:data/oot3d-azahar-vita/` (create the folder if
   needed):

   ```text
   ux0:data/oot3d-azahar-vita/
   ├── your-game.cia
   └── singlescreen_322.zip
   ```

4. Open the *Ocarina of Time 3D* bubble.

The first launch decrypts the game (about 5 minutes) and installs the mod for your region from
the zip (a few seconds). After that the game starts right away.

If you use an overclocking plugin, set the CPU to 500 MHz.

## Playing

- The display is set up for you the first time: one screen, stretched to fill the Vita's
  display, 2x internal resolution with a smooth filter, right stick as the C-stick.
- START opens the mod's pause menu (items, gear, map; L/R switch tabs). Press B there and pick
  *Mod Options* to configure the mod. Its 60 fps option is turned on for you, from the second
  launch on. If you change it yourself, the app leaves it alone.
- PS + START takes a screenshot, saved as a PNG in `ux0:data/oot3d-azahar-vita/screenshots/`.
- The PS button opens Azahar's menu: resolution, controls, save states. If an area runs slow,
  lower *Internal resolution* there.
- Quitting the game closes the app.

To update the mod, replace the zip with the new one. To play without it, delete the zip.

The app keeps everything in `ux0:data/oot3d-azahar-vita/`, so it doesn't touch a regular Azahar
install. Saves are in `sdmc/`, the decrypted game in `decrypted/` (safe to delete; it is made
again). Replace the `.cia` and the app decrypts the new one on the next launch.

Upgrading from 0.5.0 or older? The folder used to be `ux0:data/oot-azahar-vita/`. The app
renames it on its first start, with your saves, `.cia` and mod in it.

## Troubleshooting

- **"No game in ux0:data/oot3d-azahar-vita/"**: the `.cia` isn't there, or it ended up as
  `.cia.txt` or similar.
- **The HUD looks like the 3DS one**: the mod isn't loaded. Check that the zip is in
  `ux0:data/oot3d-azahar-vita/` and still zipped. If you once copied a mod folder by hand to
  `load/mods/<title ID>/`, the app uses that instead; delete it to use the zip.
- **Decryption fails**: the CIA is probably incomplete. If it needs keys the emulator doesn't
  have, put your `aes_keys.txt` next to it.
- **Graphical glitches**: add `OOT_HIDEBOTTOM=0` to `env.txt` (see below).
- **Crashes**: open an issue with `log/azahar_log.txt` and the `crashes/crash-….zip` named in
  the crash message.

### env.txt

`ux0:data/oot3d-azahar-vita/env.txt` takes `KEY=VALUE` lines. You normally don't need it.

| Key | Default | |
|---|---|---|
| `OOT_HIDEBOTTOM` | `1` | `0` draws the hidden bottom screen, in case an effect is missing. |
| `OOT_MODS` | `1` | `0` removes the mod the app installed. |
| `OOT_60FPS` | `1` | `0` doesn't turn on the mod's 60 fps option. |
| `OOT_DEFAULTS` | `1` | `0` skips the first-run display settings. |
| `OOT_COMPRESS` | `0` | `1` keeps the decrypted game compressed: less space, slower loads. |
| `OOT_AUTOQUIT` | `0` | For testing: quit after N seconds. |

## Building

You need [VitaSDK](https://vitasdk.org), clang 21 (not 22+), `lld`, `ninja` and `cmake`. See
[docs/building.md](docs/building.md) for the toolchain.

```bash
git clone --recursive https://github.com/greencalxtal/oot3d-azahar-vita.git
cd oot3d-azahar-vita
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_TOOLCHAIN_FILE=CMakeModules/toolchain-vita-clang.cmake
ninja -C build src/citra_vita/citra_vita_oot3d.vpk-vpk
```

The VPK ends up in `build/src/citra_vita/citra_vita_oot3d.vpk`. The game isn't needed to build
it.

## Changes from Grarak/azahar

- `src/core/file_sys/cia_decrypt.*`, `src/core/hw/aes/key.*`: decrypt a CIA to a CXI with the
  emulator's built-in keys, checked against the NCCH hashes.
- `src/citra_vita/oot3d_edition.*`: direct boot, decryption cache, mod install from the zip,
  first-run settings; the `citra_vita_oot3d.vpk-vpk` target.
- `src/citra_vita/data_dir.h`: a data folder of its own (`ux0:data/oot3d-azahar-vita/`).
- `src/citra_vita/sce_sys_oot3d/`: bubble and LiveArea, generated by
  `src/citra_vita/tools/oot3d_livearea.sh` from `sce_sys_oot3d/src/`.
- `src/video_core/renderer_sgxd/`: the hidden bottom screen is skipped; with the widescreen
  hack, full-width fades cover the margins.
- `vita_native/src/sgxd.c`: quitting while the app holds the GPU no longer freezes the console.
- `src/vita_compat/` and small fixes to build with older and newer VitaSDKs.

For the emulator itself, see the upstream docs: [native execution](docs/native-execution.md),
[threads](docs/threads.md), [sgxd](docs/sgxd/README.md), [debugging](docs/debugging.md).

## About AI use

I'm not hiding it: this project was built with Claude Code doing most of the work. It wrote
the decryption, the mod installer, the display tweaks and the fix for the exit freeze, and
debugged them on a real Vita through remote tools. I decided what to build, checked the
results and played the game. Every commit Claude worked on says so (`Co-Authored-By`). If you
find a bug, report it like any other; just know where the code came from.

## Credits

- The Azahar team and Grarak, for the Vita port.
- rlgcarrot, for [OoT3D: Single Screen Experience](https://gamebanana.com/mods/695893)
  (not included).
- vitaGL, Vita3K and VitaSDK.
- @TheIronUniverse, for upstream Azahar's LiveArea.
- The bubble and LiveArea art is Nintendo's. *The Legend of Zelda* is a Nintendo trademark.
  This is a non-profit fan project, not affiliated with Nintendo.

License: GPL-2.0 or later, like Azahar ([license.txt](license.txt)).
