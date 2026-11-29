// Copyright 2026 Azahar Emulator Project
// Licensed under GPLv2 or any later version
// Refer to the license.txt file included.

#pragma once

#include <array>
#include <functional>
#include <optional>
#include <string>
#include "common/common_types.h"

/**
 * A CIA's game made playable from the CIA as the player dumped it, encrypted: its main content
 * (the CXI) decrypted once, with the emulator's keys (the built-in keyblob, or the player's own
 * aes_keys.txt over it), into a file the loader reads directly. The CIA itself is never changed.
 *
 * The two layers a retail CIA has: the content's AES-CBC with the ticket's title key (which the
 * common key, slot 0x3D, decrypts), and the NCCH's own AES-CTR sections (NCCHCryptoFile, as AM's
 * installs). The result is checked against the NCCH header's hashes of its extended header, ExeFS
 * and RomFS superblocks: a wrong key gives a file that fails them and is deleted, never one that
 * loads as garbage. The TMD's SHA-256 of the content is checked too, but only warns: a CIA the
 * player rebuilt by hand may carry a stale one, and the NCCH's own hashes are what prove the keys.
 */
namespace FileSys {

struct CiaInfo {
    u64 title_id = 0;
    /// The TMD's title version (Rev 1 is 16: 0.1.0).
    u16 version = 0;
    /// The main content's CBC layer (the TMD's Encrypted flag).
    bool content_encrypted = false;
    /// The main content's size, what DecryptCia writes (uncompressed).
    u64 content_size = 0;
    /// The TMD's SHA-256 of the main content (a rebuilt CIA's changes with it, as a rule).
    std::array<u8, 32> content_hash{};
};

/// The CIA's title and how its main content is stored; nullopt when it is not a CIA.
[[nodiscard]] std::optional<CiaInfo> ProbeCia(const std::string& path);

enum class CiaDecryptStatus {
    Success,
    /// The CIA could not be opened or read.
    ErrorOpen,
    /// Not a CIA, or one without an NCCH main content.
    ErrorInvalid,
    /// The ticket's title key could not be decrypted: no common key (slot0x3DKeyX, commonN).
    ErrorNoTitleKey,
    /// The content is no NCCH once decrypted: the common key is wrong.
    ErrorTitleKey,
    /// The NCCH's keys are missing (slot0x2CKeyX, or the 7.x/New 3DS slot it uses).
    ErrorNcchKeys,
    /// The output could not be written (the memory card full?).
    ErrorWrite,
    /// The decrypted NCCH failed its own hashes: a wrong NCCH key or generatorConstant.
    ErrorVerify,
    /// The progress callback asked to stop.
    Aborted,
};

[[nodiscard]] const char* CiaDecryptStatusName(CiaDecryptStatus status);

/// Progress: bytes of the main content done, of all. Returning false stops the decryption, and
/// nothing is left behind.
using CiaDecryptProgress = std::function<bool(u64 done, u64 total)>;

/**
 * Writes the CIA's main content, decrypted, to `out_path` (a Z3DS-compressed CXI with
 * `compress`). Written to `out_path`.part first and renamed once it passed its hashes. The keys
 * are HW::AES's: InitKeys's and those the player's aes_keys.txt added (HW::AES::LoadUserKeys).
 */
[[nodiscard]] CiaDecryptStatus DecryptCia(const std::string& cia_path, const std::string& out_path,
                                          bool compress, const CiaDecryptProgress& progress);

/// Whether `path` is a decrypted NCCH (a CXI, plain or Z3DS) whose hashes hold: the check
/// DecryptCia makes of what it wrote, for a cached file before it is used again.
[[nodiscard]] bool VerifyDecryptedNcch(const std::string& path);

} // namespace FileSys
