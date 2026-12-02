// Copyright 2026 Azahar Emulator Project
// Licensed under GPLv2 or any later version
// Refer to the license.txt file included.

#pragma once

#include <functional>
#include <string>
#include "common/common_types.h"
#include "citra_vita/data_dir.h"

/**
 * The Ocarina of Time 3D edition (AZAHAR_OOT3D_EDITION): an app of its own that starts the game
 * at once, with no game list.
 *
 * The edition keeps all its data in ux0:data/oot-azahar-vita/ (citra_vita/data_dir.h), apart
 * from a regular Azahar's. The player copies their CIA, encrypted or not, into that folder (of
 * several, the one changed last counts). The first start with that CIA decrypts its game once
 * into its decrypted/ (FileSys::DecryptCia, a minute or two) with the emulator's own keys, or
 * with an aes_keys.txt the player put beside the CIA (optional, over them); every start after
 * runs that file, checked by its hashes first. A stamp beside the cache (name, size, time and
 * the TMD's content hash) ties it to the CIA it came from: a CIA the player rebuilt is decrypted
 * again, and the old cache deleted. The CIA stays as it was. A decrypted .3ds/.cci/.cxi there
 * runs as it is.
 *
 * The single screen HUD mod (LayeredFS) comes from a zip the player dropped beside the CIA
 * (the mod's download as it is: its <...>/load/mods/<title ID>/ is unpacked), or else from the
 * vpk (app0:mods/<title ID>/), into the emulator's load/mods/ when it differs from the copy
 * there; a mod folder the player put there themself is left alone. The game's own settings get the single screen layout and the right
 * stick as the C-stick the first time; the player's later changes stay.
 *
 * ux0:data/oot-azahar-vita/env.txt, KEY=VALUE per line, turns the edition's switches (EnvValue).
 */
namespace VitaFrontend::Oot3d {

// The player's files sit at the top of the edition's own data folder, beside the emulator's.
inline constexpr char DataDirectory[] = VITA_DATA_DIR;
inline constexpr char CacheDirectory[] = VITA_DATA_DIR "decrypted/";
inline constexpr char UserKeysFile[] = VITA_DATA_DIR "aes_keys.txt";
inline constexpr char EnvFile[] = VITA_DATA_DIR "env.txt";
inline constexpr char BundledModsDirectory[] = "app0:mods/";

/// Ocarina of Time 3D's title IDs (JPN, USA, EUR, KOR, CHN/TWN).
[[nodiscard]] bool IsOcarinaOfTime3d(u64 title_id);

/// ux0:data/oot-azahar-vita/env.txt's value for `key`, or `fallback`. Read once.
[[nodiscard]] int EnvValue(const char* key, int fallback);

/// What a step shows: a line of text and a fraction done (below 0, no bar). Called often during
/// the decryption; it presents a frame.
using ShowProgress = std::function<void(const std::string& text, float fraction)>;

struct PreparedGame {
    /// The file to load; empty on an error.
    std::string path;
    u64 title_id = 0;
    /// What went wrong, for the player, with what to do; empty on success.
    std::string error;
};

/**
 * Finds the game in ux0:data/oot-azahar-vita/ and makes it loadable: the cached decryption of a CIA
 * (decrypting it first when there is none, or the one there fails its hashes), or a decrypted
 * file as it is. One CIA or game file is expected; with several, the first by name.
 */
[[nodiscard]] PreparedGame PrepareGame(const ShowProgress& show);

/// Installs the mod for `title_id` in the emulator's load/mods/<ID>/: unpacked from the newest
/// zip in the data folder that holds a <...>/load/mods/<ID>/ (showing its progress), or else
/// copied from the vpk (app0:mods/<ID>/). Only replaces a copy the app made itself (or none),
/// and only when it came from another zip or version; a mod from a zip that is gone is removed.
/// Turned off with OOT_MODS=0, which also takes the app's copy away.
void InstallMods(u64 title_id, const ShowProgress& show);

/// The single screen mod's "60 FPS Interpolation" on, in its options file in the game's save
/// data, unless the player has set it either way (OOT_60FPS=0 leaves it alone).
void DefaultModTo60Fps(u64 title_id);

/// The game's own settings, the first time it runs: the single screen layout, the right stick
/// as the C-stick (the mod's free camera). Settings the player chose later stay as they are.
void ApplyFirstRunSettings(const std::string& game_path);

/// The edition's switches that follow the settings: the bottom screen's draws left out while the
/// top screen shows alone (OOT_HIDEBOTTOM, on by default).
void ApplyRuntimeSwitches();

} // namespace VitaFrontend::Oot3d
