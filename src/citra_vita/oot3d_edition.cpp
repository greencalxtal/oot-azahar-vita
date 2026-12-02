// Copyright 2026 Azahar Emulator Project
// Licensed under GPLv2 or any later version
// Refer to the license.txt file included.

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <optional>
#include <vector>
#include <fmt/format.h>
#include <psp2/io/devctl.h>
#include <psp2/kernel/processmgr.h>
#include <sys/stat.h>
#include <zlib.h>
#include "citra_vita/config.h"
#include "citra_vita/oot3d_edition.h"
#include "common/file_util.h"
#include "common/logging/log.h"
#include "common/string_util.h"
#include "core/file_sys/cia_decrypt.h"
#include "core/hw/aes/key.h"

namespace VitaFrontend::Oot3d {

namespace {

constexpr u64 MiB = 1024 * 1024;
/// What the app installed in a mod folder, kept beside its copy: the vpk's mod version
/// (app0:mods/VERSION), or ZipStampPrefix and the zip it came from. A folder without one is the
/// player's own.
constexpr char BundledStampName[] = ".oot3d-edition";
constexpr char ZipStampPrefix[] = "zip:";

std::string Lower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

std::string Extension(const std::string& name) {
    const auto dot = name.rfind('.');
    return dot == std::string::npos ? std::string{} : Lower(name.substr(dot));
}

bool IsCia(const std::string& name) {
    return Extension(name) == ".cia";
}

/// The formats the loader runs as they are (decrypted): Z3DS-compressed ones too.
bool IsDecryptedGame(const std::string& name) {
    static const std::vector<std::string> extensions{".3ds", ".cci", ".cxi",
                                                     ".zcci", ".zcxi", ".z3ds"};
    return std::find(extensions.begin(), extensions.end(), Extension(name)) != extensions.end();
}

/// The files directly in `directory` (no folders), sorted by name.
std::vector<std::string> FilesIn(const std::string& directory) {
    std::vector<std::string> names;
    FileUtil::ForeachDirectoryEntry(
        nullptr, directory,
        [&](u64*, const std::string& dir, const std::string& name) {
            if (!FileUtil::IsDirectory(dir + name)) {
                names.push_back(name);
            }
            return true;
        });
    std::sort(names.begin(), names.end());
    return names;
}

std::optional<u64> FreeBytes(const char* device) {
    struct {
        u64 max_size;
        u64 free_size;
        u32 cluster_size;
        u32 unknown;
    } space{};
    if (sceIoDevctl(device, 0x3001, nullptr, 0, &space, sizeof(space)) < 0) {
        return std::nullopt;
    }
    return space.free_size;
}

bool CopyTree(const std::string& from, const std::string& to) {
    if (!FileUtil::CreateFullPath(to)) {
        return false;
    }
    return FileUtil::ForeachDirectoryEntry(
        nullptr, from, [&](u64*, const std::string& dir, const std::string& name) {
            const std::string source = dir + name;
            if (FileUtil::IsDirectory(source)) {
                return CopyTree(source + "/", to + name + "/");
            }
            if (!FileUtil::Copy(source, to + name)) {
                LOG_ERROR(Frontend, "oot3d: could not copy {} to {}{}", source, to, name);
                return false;
            }
            return true;
        });
}

std::string TitleIdText(u64 title_id) {
    return fmt::format("{:016X}", title_id);
}

std::string MissingKeys() {
    std::string missing;
    if (!HW::AES::IsKeyXAvailable(HW::AES::KeySlotID::NCCHSecure1)) {
        missing += " slot0x2CKeyX";
    }
    if (!HW::AES::IsKeyXAvailable(HW::AES::KeySlotID::TicketCommonKey)) {
        missing += " slot0x3DKeyX";
    }
    return missing;
}

/// The keys to decrypt with: the emulator's (sysdata/aes_keys.txt, else its built-in keyblob),
/// the built-in ones for any a sysdata file lacks, and an optional aes_keys.txt of the player's
/// beside the game over them all. Whether the player's file was read; `missing` names what
/// is still absent.
bool LoadKeys(std::string& missing) {
    HW::AES::InitKeys();
    if (!MissingKeys().empty() && HW::AES::LoadBuiltInKeys()) {
        LOG_INFO(Frontend, "oot3d: the built-in keys added to sysdata's");
    }
    std::string text;
    const bool player = FileUtil::ReadFileToString(true, UserKeysFile, text) > 0;
    if (player) {
        HW::AES::LoadUserKeys(text);
        LOG_INFO(Frontend, "oot3d: keys read from {}", UserKeysFile);
    }
    missing = MissingKeys();
    return player;
}

std::string KeysHelp(bool player_keys) {
    if (player_keys) {
        return fmt::format("The keys in {} were used, and they may be wrong. Delete it to use the "
                           "emulator's own keys.",
                           UserKeysFile);
    }
    return fmt::format("The emulator's own keys did not work. If you have your console's "
                       "aes_keys.txt, copy it to {} and open the game again.",
                       UserKeysFile);
}

long long ModifiedTime(const std::string& path) {
    struct stat st {};
    return stat(path.c_str(), &st) == 0 ? static_cast<long long>(st.st_mtime) : 0;
}

/// What identifies the CIA a cache was made from: a CIA rebuilt by the player gets a new one.
std::string CiaStamp(const std::string& name, const std::string& path,
                     const FileSys::CiaInfo& info) {
    std::string hash;
    for (const u8 b : info.content_hash) {
        hash += fmt::format("{:02x}", b);
    }
    return fmt::format("{}\n{}\n{}\n{}\n", name, FileUtil::GetSize(path), ModifiedTime(path),
                       hash);
}

// The mod as the player downloads it (OoT3D: Single Screen Experience's zip, one folder per
// region), dropped beside the CIA: its <...>/load/mods/<title ID>/ is unpacked in place. A
// zip reader just big enough for that (stored or deflated entries, no zip64, no encryption).

u32 ReadLe32(const u8* p) {
    return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<u32>(p[3]) << 24);
}
u16 ReadLe16(const u8* p) {
    return static_cast<u16>(p[0] | (p[1] << 8));
}

struct ZipEntry {
    /// Where it goes, below load/mods/<title ID>/.
    std::string path;
    u16 method = 0;
    u32 crc = 0;
    u32 packed_size = 0;
    u32 size = 0;
    u32 local_offset = 0;
};

/// The entries of `zip_path` under some <...>/load/mods/<ID>/ (`id` in lower case), or nothing
/// when the zip is unreadable or has no such entry.
std::vector<ZipEntry> ModEntriesIn(const std::string& zip_path, const std::string& id) {
    std::vector<ZipEntry> entries;
    FileUtil::IOFile file(zip_path, "rb");
    const u64 file_size = file.IsOpen() ? file.GetSize() : 0;
    if (file_size < 22) {
        return entries;
    }
    // The end of central directory record: within the last 64 KiB + 22 bytes (its comment).
    const u64 tail_size = std::min<u64>(file_size, 0xFFFF + 22);
    std::vector<u8> tail(tail_size);
    if (!file.Seek(static_cast<s64>(file_size - tail_size), SEEK_SET) ||
        file.ReadBytes(tail.data(), tail.size()) != tail.size()) {
        return entries;
    }
    std::optional<std::size_t> end_record;
    for (std::size_t at = tail_size - 22 + 1; at-- > 0;) {
        if (ReadLe32(&tail[at]) == 0x06054b50) {
            end_record = at;
            break;
        }
    }
    if (!end_record) {
        return entries;
    }
    const u8* end = &tail[*end_record];
    const u32 directory_size = ReadLe32(end + 12);
    const u32 directory_offset = ReadLe32(end + 16);
    if (directory_offset == 0xFFFFFFFF ||
        static_cast<u64>(directory_offset) + directory_size > file_size) {
        return entries;
    }
    std::vector<u8> directory(directory_size);
    if (!file.Seek(directory_offset, SEEK_SET) ||
        file.ReadBytes(directory.data(), directory.size()) != directory.size()) {
        return entries;
    }
    const std::string marker = "load/mods/" + id + "/";
    for (std::size_t at = 0; at + 46 <= directory.size();) {
        const u8* header = &directory[at];
        if (ReadLe32(header) != 0x02014b50) {
            break;
        }
        const u16 name_size = ReadLe16(header + 28);
        const std::size_t next =
            at + 46 + name_size + ReadLe16(header + 30) + ReadLe16(header + 32);
        if (next > directory.size()) {
            break;
        }
        std::string name(reinterpret_cast<const char*>(header + 46), name_size);
        std::replace(name.begin(), name.end(), '\\', '/');
        const std::size_t found = Lower(name).find(marker);
        const bool encrypted = (ReadLe16(header + 8) & 1) != 0;
        if (found != std::string::npos && !encrypted && name.back() != '/' &&
            name.find("__MACOSX") == std::string::npos) {
            ZipEntry entry;
            entry.path = name.substr(found + marker.size());
            entry.method = ReadLe16(header + 10);
            entry.crc = ReadLe32(header + 16);
            entry.packed_size = ReadLe32(header + 20);
            entry.size = ReadLe32(header + 24);
            entry.local_offset = ReadLe32(header + 42);
            const bool safe = entry.path.find("..") == std::string::npos;
            if (safe && !entry.path.empty()) {
                entries.push_back(std::move(entry));
            }
        }
        at = next;
    }
    return entries;
}

/// Writes `entry` of the open zip to `to`, checking its CRC. Adds what it read to `done`.
bool UnpackEntry(FileUtil::IOFile& zip, const ZipEntry& entry, const std::string& to,
                 u64& done, const std::function<void(u64)>& progress) {
    if (entry.method != 0 && entry.method != 8) {
        LOG_ERROR(Frontend, "oot3d: {} is packed with method {} (only stored and deflate)",
                  entry.path, entry.method);
        return false;
    }
    u8 local[30];
    if (!zip.Seek(entry.local_offset, SEEK_SET) || zip.ReadBytes(local, 30) != 30 ||
        ReadLe32(local) != 0x04034b50) {
        return false;
    }
    if (!zip.Seek(static_cast<s64>(entry.local_offset) + 30 + ReadLe16(local + 26) +
                      ReadLe16(local + 28),
                  SEEK_SET)) {
        return false;
    }
    if (!FileUtil::CreateFullPath(to)) {
        return false;
    }
    FileUtil::IOFile out(to, "wb");
    if (!out.IsOpen()) {
        return false;
    }
    z_stream z{};
    if (entry.method == 8 && inflateInit2(&z, -MAX_WBITS) != Z_OK) {
        return false;
    }
    std::vector<u8> in(64 * 1024);
    std::vector<u8> buffer(256 * 1024);
    uLong crc = crc32(0, Z_NULL, 0);
    u64 written = 0;
    u32 left = entry.packed_size;
    bool ok = true;
    bool finished = false;
    while (ok && !finished) {
        const u32 chunk = std::min<u32>(left, static_cast<u32>(in.size()));
        if (chunk > 0 && zip.ReadBytes(in.data(), chunk) != chunk) {
            ok = false;
            break;
        }
        left -= chunk;
        done += chunk;
        progress(done);
        if (entry.method == 0) {
            ok = out.WriteBytes(in.data(), chunk) == chunk;
            crc = crc32(crc, in.data(), chunk);
            written += chunk;
            finished = left == 0;
            continue;
        }
        z.next_in = in.data();
        z.avail_in = chunk;
        do {
            z.next_out = buffer.data();
            z.avail_out = static_cast<uInt>(buffer.size());
            const int result = inflate(&z, Z_NO_FLUSH);
            if (result != Z_OK && result != Z_STREAM_END &&
                !(result == Z_BUF_ERROR && z.avail_in == 0)) {
                ok = false;
                break;
            }
            const std::size_t produced = buffer.size() - z.avail_out;
            ok = out.WriteBytes(buffer.data(), produced) == produced;
            crc = crc32(crc, buffer.data(), static_cast<uInt>(produced));
            written += produced;
            finished = result == Z_STREAM_END;
        } while (ok && !finished && z.avail_out == 0);
        if (ok && !finished && left == 0 && z.avail_in == 0) {
            ok = false; // The data ended before the stream did.
        }
    }
    if (entry.method == 8) {
        inflateEnd(&z);
    }
    ok = ok && out.Close() && written == entry.size && crc == entry.crc;
    if (!ok) {
        LOG_ERROR(Frontend, "oot3d: {} could not be unpacked to {}", entry.path, to);
    }
    return ok;
}

struct ModZip {
    std::string path;
    std::string stamp;
    std::vector<ZipEntry> entries;
};

/// Of the zips in the data folder, the newest that holds a mod for `id`.
std::optional<ModZip> FindModZip(const std::string& id) {
    std::optional<ModZip> best;
    long long best_time = 0;
    for (const std::string& name : FilesIn(DataDirectory)) {
        if (Extension(name) != ".zip") {
            continue;
        }
        const std::string path = DataDirectory + name;
        const long long time = ModifiedTime(path);
        if (best && time <= best_time) {
            continue;
        }
        std::vector<ZipEntry> entries = ModEntriesIn(path, Lower(id));
        if (entries.empty()) {
            LOG_INFO(Frontend, "oot3d: {} holds no mod for {}", name, id);
            continue;
        }
        best = ModZip{path,
                      fmt::format("{}{}\n{}\n{}\n", ZipStampPrefix, name,
                                  FileUtil::GetSize(path), time),
                      std::move(entries)};
        best_time = time;
    }
    return best;
}

/// Unpacks the mod of `zip` into `target` (emptied first). The stamp is written first as
/// "incomplete" so that an interrupted unpack is ours and done again on the next start.
bool UnpackModZip(const ModZip& zip, const std::string& target, const ShowProgress& show) {
    FileUtil::DeleteDirRecursively(target);
    FileUtil::CreateFullPath(target);
    const std::string stamp_path = target + BundledStampName;
    FileUtil::WriteStringToFile(true, stamp_path, std::string{ZipStampPrefix} + "incomplete");
    FileUtil::IOFile file(zip.path, "rb");
    if (!file.IsOpen()) {
        return false;
    }
    u64 total = 0;
    for (const ZipEntry& entry : zip.entries) {
        total += entry.packed_size;
    }
    u64 done = 0;
    u64 shown = 0;
    const auto progress = [&](u64 now) {
        if (now - shown >= MiB || now == total) {
            shown = now;
            show(fmt::format("Installing the mod...\n{} / {} MiB", now / MiB,
                             (total + MiB - 1) / MiB),
                 total > 0 ? static_cast<float>(now) / static_cast<float>(total) : -1.0f);
        }
    };
    progress(0);
    for (const ZipEntry& entry : zip.entries) {
        if (!UnpackEntry(file, entry, target + entry.path, done, progress)) {
            return false;
        }
    }
    return FileUtil::WriteStringToFile(true, stamp_path, zip.stamp);
}

/// The cache's files for `title_id` (any version, form or stamp, half-written ones too).
void DeleteCachesOf(u64 title_id) {
    const std::string prefix = TitleIdText(title_id);
    for (const std::string& name : FilesIn(CacheDirectory)) {
        if (name.starts_with(prefix)) {
            FileUtil::Delete(CacheDirectory + name);
            LOG_INFO(Frontend, "oot3d: old cache {} deleted", name);
        }
    }
}

} // Anonymous namespace

bool IsOcarinaOfTime3d(u64 title_id) {
    switch (title_id) {
    case 0x0004000000033400: // JPN
    case 0x0004000000033500: // USA
    case 0x0004000000033600: // EUR
    case 0x000400000008F800: // KOR
    case 0x000400000008F900: // CHN/TWN
        return true;
    default:
        return false;
    }
}

int EnvValue(const char* key, int fallback) {
    static const std::map<std::string, std::string> values = [] {
        std::map<std::string, std::string> read;
        std::string text;
        FileUtil::ReadFileToString(true, EnvFile, text);
        for (const std::string& raw : Common::SplitString(text, '\n')) {
            const std::string line{Common::StripSpaces(raw)};
            const auto equals = line.find('=');
            if (line.empty() || line[0] == '#' || equals == std::string::npos) {
                continue;
            }
            read[std::string{Common::StripSpaces(line.substr(0, equals))}] =
                std::string{Common::StripSpaces(line.substr(equals + 1))};
        }
        for (const auto& [k, v] : read) {
            LOG_INFO(Frontend, "oot3d: env {}={}", k, v);
        }
        return read;
    }();
    const auto it = values.find(key);
    if (it == values.end() || it->second.empty()) {
        return fallback;
    }
    return std::atoi(it->second.c_str());
}

PreparedGame PrepareGame(const ShowProgress& show) {
    PreparedGame game;
    FileUtil::CreateFullPath(CacheDirectory);
    const std::vector<std::string> files = FilesIn(DataDirectory);

    // A decrypted game runs as it is; a CIA goes through the cache. Of several CIAs, the one
    // changed last: the player's newest rebuild.
    std::optional<std::string> cia;
    long long cia_time = 0;
    for (const std::string& name : files) {
        if (!IsCia(name)) {
            continue;
        }
        const long long time = ModifiedTime(DataDirectory + name);
        if (!cia || time > cia_time) {
            cia = name;
            cia_time = time;
        }
    }
    if (!cia) {
        for (const std::string& name : files) {
            if (IsDecryptedGame(name)) {
                game.path = DataDirectory + name;
                LOG_INFO(Frontend, "oot3d: running {} as it is", game.path);
                return game;
            }
        }
        game.error = fmt::format("No game in {}.\n\nCopy your Ocarina of Time 3D .cia there "
                                 "(encrypted or decrypted, as it is).",
                                 DataDirectory);
        return game;
    }

    const std::string cia_path = DataDirectory + *cia;
    show(fmt::format("Reading {}...", *cia), -1.0f);
    const auto info = FileSys::ProbeCia(cia_path);
    if (!info) {
        game.error = fmt::format("{} is not a valid CIA.", cia_path);
        return game;
    }
    game.title_id = info->title_id;
    if (!IsOcarinaOfTime3d(info->title_id)) {
        LOG_WARNING(Frontend, "oot3d: {} is title {:016X}, not Ocarina of Time 3D", cia_path,
                    info->title_id);
    }

    const bool compress = EnvValue("OOT_COMPRESS", 0) != 0;
    const std::string cache = fmt::format("{}{}-v{}{}", CacheDirectory, TitleIdText(info->title_id),
                                          info->version, compress ? ".zcxi" : ".cxi");
    // The other form's cache (OOT_COMPRESS changed) serves as well.
    const std::string other = fmt::format("{}{}-v{}{}", CacheDirectory,
                                          TitleIdText(info->title_id), info->version,
                                          compress ? ".cxi" : ".zcxi");
    // The stamp beside the cache says which CIA it was made from: another CIA (a new rebuild,
    // same title and version) makes it stale.
    const std::string stamp = CiaStamp(*cia, cia_path, *info);
    const std::string stamp_path = fmt::format("{}{}-v{}.src", CacheDirectory,
                                               TitleIdText(info->title_id), info->version);
    std::string cached_stamp;
    FileUtil::ReadFileToString(true, stamp_path, cached_stamp);
    const bool same_cia = cached_stamp == stamp;
    if (!same_cia && !cached_stamp.empty()) {
        LOG_INFO(Frontend, "oot3d: {} is not the CIA the cache was made from", *cia);
    }
    for (const std::string& candidate : {cache, other}) {
        if (same_cia && FileUtil::Exists(candidate)) {
            show("Checking the decrypted game...", -1.0f);
            if (FileSys::VerifyDecryptedNcch(candidate)) {
                game.path = candidate;
                LOG_INFO(Frontend, "oot3d: cached {}", candidate);
                return game;
            }
            LOG_ERROR(Frontend, "oot3d: {} failed its check; decrypted again", candidate);
            FileUtil::Delete(candidate);
        }
    }

    // The first start with this CIA: decrypt once, after the caches of any other.
    DeleteCachesOf(info->title_id);
    std::string missing;
    const bool player_keys = LoadKeys(missing);
    if (!missing.empty()) {
        game.error = fmt::format("Keys needed to decrypt the CIA are missing:{}.\n\n{}", missing,
                                 KeysHelp(player_keys));
        return game;
    }
    if (const auto free = FreeBytes("ux0:"); free && *free < info->content_size + 16 * MiB) {
        game.error = fmt::format("The decrypted game needs {} MiB free on ux0: "
                                 "({} MiB free).",
                                 (info->content_size + 16 * MiB) / MiB, *free / MiB);
        return game;
    }

    const u64 start = sceKernelGetProcessTimeWide();
    const std::string title = fmt::format("Preparing the game (first time only): "
                                          "decrypting {} MiB...",
                                          info->content_size / MiB);
    show(title, 0.0f);
    const auto status = FileSys::DecryptCia(cia_path, cache, compress, [&](u64 done, u64 total) {
        const double seconds = static_cast<double>(sceKernelGetProcessTimeWide() - start) / 1e6;
        const double rate = seconds > 0 ? static_cast<double>(done) / MiB / seconds : 0.0;
        show(fmt::format("{}\n{} / {} MiB  ({:.1f} MiB/s)", title, done / MiB, total / MiB, rate),
             static_cast<float>(done) / static_cast<float>(total));
        return true;
    });
    LOG_INFO(Frontend, "oot3d: decryption {} in {:.1f} s", FileSys::CiaDecryptStatusName(status),
             static_cast<double>(sceKernelGetProcessTimeWide() - start) / 1e6);
    if (status != FileSys::CiaDecryptStatus::Success) {
        game.error = fmt::format("The CIA could not be decrypted: {}.", FileSys::CiaDecryptStatusName(status));
        if (status == FileSys::CiaDecryptStatus::ErrorNoTitleKey ||
            status == FileSys::CiaDecryptStatus::ErrorTitleKey ||
            status == FileSys::CiaDecryptStatus::ErrorNcchKeys ||
            status == FileSys::CiaDecryptStatus::ErrorVerify) {
            game.error += "\n\n" + KeysHelp(player_keys);
        }
        return game;
    }
    FileUtil::WriteStringToFile(true, stamp_path, stamp);
    game.path = cache;
    return game;
}

void InstallMods(u64 title_id, const ShowProgress& show) {
    const std::string id = TitleIdText(title_id);
    const std::string bundled = fmt::format("{}{}/", BundledModsDirectory, id);
    const std::string target =
        fmt::format("{}mods/{}/", FileUtil::GetUserPath(FileUtil::UserPath::LoadDir), id);
    const std::string stamp_path = target + BundledStampName;

    std::string installed;
    const bool ours = FileUtil::ReadFileToString(true, stamp_path, installed) > 0;
    if (EnvValue("OOT_MODS", 1) == 0) {
        if (ours) {
            FileUtil::DeleteDirRecursively(target);
            LOG_INFO(Frontend, "oot3d: OOT_MODS=0, the app's mod taken out of {}", target);
        }
        return;
    }
    if (FileUtil::IsDirectory(target) && !ours) {
        LOG_INFO(Frontend, "oot3d: {} holds the player's own mod; left as it is", target);
        return;
    }

    // A mod zip beside the CIA comes first: the player put it there.
    if (const std::optional<ModZip> zip = FindModZip(id)) {
        if (ours && installed == zip->stamp) {
            return;
        }
        if (!UnpackModZip(*zip, target, show)) {
            LOG_ERROR(Frontend, "oot3d: the mod in {} could not be installed", zip->path);
            FileUtil::DeleteDirRecursively(target);
            return;
        }
        LOG_INFO(Frontend, "oot3d: mod from {} installed in {} ({} files)", zip->path, target,
                 zip->entries.size());
        return;
    }
    if (ours && installed.starts_with(ZipStampPrefix)) {
        // Its zip was taken away: so is the mod.
        FileUtil::DeleteDirRecursively(target);
        LOG_INFO(Frontend, "oot3d: the mod's zip is gone; {} removed", target);
    }

    if (!FileUtil::IsDirectory(bundled)) {
        LOG_INFO(Frontend, "oot3d: no mod zip, and the vpk carries no mod for {}", id);
        return;
    }
    std::string version;
    FileUtil::ReadFileToString(true, std::string{BundledModsDirectory} + "VERSION", version);
    version = std::string{Common::StripSpaces(version)};
    if (version.empty()) {
        version = "unversioned";
    }
    if (ours && std::string{Common::StripSpaces(installed)} == version) {
        return;
    }
    FileUtil::DeleteDirRecursively(target);
    if (!CopyTree(bundled, target)) {
        LOG_ERROR(Frontend, "oot3d: the vpk's mod could not be copied to {}", target);
        FileUtil::DeleteDirRecursively(target);
        return;
    }
    FileUtil::WriteStringToFile(true, stamp_path, version);
    LOG_INFO(Frontend, "oot3d: mod {} copied to {}", version, target);
}

void DefaultModTo60Fps(u64 title_id) {
    if (EnvValue("OOT_60FPS", 1) == 0) {
        return;
    }
    // Single Screen Experience keeps its Mod Options in the game's save data, modopts.dat
    // (3.2.2: 448 bytes, "RLG" 2, a second block "MPF1" at 64). Byte 0x33 is "60 FPS
    // Interpolation": 0 as the mod first writes the file (never chosen: 30 fps), 1 off, 2 on.
    // Only a 0 becomes a 2, so the player's own choice stays. The file appears on the mod's
    // first start, so a new player gets 60 fps from the second start on.
    const std::string path =
        fmt::format("{}title/{:08x}/{:08x}/data/00000001/modopts.dat",
                    FileUtil::GetUserPath(FileUtil::UserPath::SDMCDir),
                    static_cast<u32>(title_id >> 32), static_cast<u32>(title_id));
    std::string data;
    if (FileUtil::ReadFileToString(false, path, data) == 0) {
        return;
    }
    constexpr std::size_t FpsOffset = 0x33;
    if (data.size() != 448 || data.compare(0, 4, "RLG\x02") != 0 ||
        data.compare(64, 4, "MPF1") != 0) {
        LOG_WARNING(Frontend, "oot3d: {} is not the modopts.dat this app knows; left as it is",
                    path);
        return;
    }
    if (data[FpsOffset] != 0) {
        return;
    }
    data[FpsOffset] = 2;
    if (FileUtil::WriteStringToFile(false, path, data) == data.size()) {
        LOG_INFO(Frontend, "oot3d: the mod's 60 fps option turned on in {}", path);
    } else {
        LOG_ERROR(Frontend, "oot3d: {} could not be written", path);
    }
}

void ApplyFirstRunSettings(const std::string& game_path) {
    const std::string key = Config::TitleKeyOf(game_path);
    if (Config::HasTitleValues(key) || EnvValue("OOT_DEFAULTS", 1) == 0) {
        return;
    }
    // The single screen HUD mod puts everything on the top screen: the top screen alone fills the
    // display, and the bottom one is never drawn (ApplyRuntimeSwitches).
    Config::SetTitleValue(key, Config::Option::ScreenLayout,
                          static_cast<int>(Config::Layout::SingleScreen));
    // The mod's free camera reads the C-stick.
    Config::SetTitleValue(key, Config::Option::RightStick,
                          static_cast<int>(Config::RightStickMode::CStick));
    // The whole display: the picture stretched to its width (6% wider). The widescreen hack
    // shows more of the 3D scene instead, but the game's 2D layers that are not one full-width
    // quad (the pause menu) stop at the 3DS's width there. At 2x internal resolution (800x480,
    // near the display's own) the picture is sharp, and the game held its frame rate in tests
    // (indoors 60 fps with a 60 fps mod, Kokiri Forest 59-60, Hyrule Field 52-60).
    Config::SetTitleValue(key, Config::Option::Widescreen, 2);
    Config::SetTitleValue(key, Config::Option::TopScale, 4);
    Config::Save();
    LOG_INFO(Frontend, "oot3d: first run settings for {}", key);
}

void ApplyRuntimeSwitches() {
    Config::SetSkipHiddenBottom(EnvValue("OOT_HIDEBOTTOM", 1) != 0);
}

} // namespace VitaFrontend::Oot3d
