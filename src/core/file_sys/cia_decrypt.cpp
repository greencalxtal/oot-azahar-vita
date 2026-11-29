// Copyright 2026 Azahar Emulator Project
// Licensed under GPLv2 or any later version
// Refer to the license.txt file included.

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <vector>
#include <cryptopp/aes.h>
#include <cryptopp/modes.h>
#include <cryptopp/sha.h>
#include "common/file_util.h"
#include "common/logging/log.h"
#include "common/file_derived.h"
#include "core/file_sys/cia_container.h"
#include "core/file_sys/cia_decrypt.h"
#include "core/file_sys/ncch_container.h"
#include "core/file_sys/title_metadata.h"
#include "core/hle/service/am/am.h"

namespace FileSys {

namespace {

constexpr u64 MediaUnit = 0x200;
/// A round of 1 MiB, as InstallCIA's: on the Vita's memory card each read and write costs tens of
/// ms whatever its size.
constexpr std::size_t ChunkSize = 0x100000;

using Sha256 = std::array<u8, CryptoPP::SHA256::DIGESTSIZE>;

/// The main content's record: the one whose content index is 0.
std::optional<std::size_t> MainContentRecord(const TitleMetadata& tmd) {
    for (std::size_t i = 0; i < tmd.GetContentCount(); i++) {
        if (tmd.GetContentIndexByIndex(i) == 0) {
            return i;
        }
    }
    return std::nullopt;
}

/// SHA-256 of `size` bytes at `offset` of `file`; nullopt when they could not be read.
std::optional<Sha256> HashRange(FileUtil::IOFileBase& file, u64 offset, u64 size) {
    CryptoPP::SHA256 sha;
    std::vector<u8> buffer(std::min<u64>(size, ChunkSize));
    u64 done = 0;
    while (done < size) {
        const std::size_t want = static_cast<std::size_t>(std::min<u64>(size - done, ChunkSize));
        if (file.ReadAtBytes(buffer.data(), want, static_cast<std::size_t>(offset + done)) !=
            want) {
            return std::nullopt;
        }
        sha.Update(buffer.data(), want);
        done += want;
    }
    Sha256 digest;
    sha.Final(digest.data());
    return digest;
}

std::unique_ptr<FileUtil::IOFileBase> OpenNcchForRead(const std::string& path) {
    std::unique_ptr<FileUtil::IOFileBase> file = std::make_unique<FileUtil::IOFile>(path, "rb");
    if (!file->IsOpen()) {
        return nullptr;
    }
    if (FileUtil::Z3DSReadIOFile::GetUnderlyingFileMagic(file.get()) != std::nullopt) {
        file = std::make_unique<FileUtil::Z3DSReadIOFile>(std::move(file));
    }
    return file;
}

} // Anonymous namespace

const char* CiaDecryptStatusName(CiaDecryptStatus status) {
    switch (status) {
    case CiaDecryptStatus::Success:
        return "success";
    case CiaDecryptStatus::ErrorOpen:
        return "the CIA could not be read";
    case CiaDecryptStatus::ErrorInvalid:
        return "not a CIA with a game in it";
    case CiaDecryptStatus::ErrorNoTitleKey:
        return "the common key is missing (slot0x3DKeyX, common0)";
    case CiaDecryptStatus::ErrorTitleKey:
        return "the common key is wrong (the content is no NCCH once decrypted)";
    case CiaDecryptStatus::ErrorNcchKeys:
        return "the NCCH key is missing (slot0x2CKeyX)";
    case CiaDecryptStatus::ErrorWrite:
        return "the decrypted game could not be written (is the memory card full?)";
    case CiaDecryptStatus::ErrorVerify:
        return "the NCCH key or generatorConstant is wrong (the game's hashes did not match)";
    case CiaDecryptStatus::Aborted:
        return "stopped";
    }
    return "unknown";
}

std::optional<CiaInfo> ProbeCia(const std::string& path) {
    FileUtil::IOFile file(path, "rb");
    if (!file.IsOpen()) {
        return std::nullopt;
    }
    CIAContainer container;
    if (container.Load(&file) != Loader::ResultStatus::Success) {
        return std::nullopt;
    }
    const TitleMetadata& tmd = container.GetTitleMetadata();
    const auto record = MainContentRecord(tmd);
    if (!record) {
        return std::nullopt;
    }
    CiaInfo info;
    info.title_id = tmd.GetTitleID();
    info.version = tmd.GetTitleVersion();
    info.content_encrypted =
        (tmd.GetContentTypeByIndex(*record) & TMDContentTypeFlag::Encrypted) != 0;
    info.content_size = tmd.GetContentSizeByIndex(*record);
    const auto& hash = tmd.GetContentHashByIndex(*record);
    std::copy(hash.begin(), hash.end(), info.content_hash.begin());
    return info;
}

bool VerifyDecryptedNcch(const std::string& path) {
    const auto file = OpenNcchForRead(path);
    if (!file) {
        return false;
    }
    NCCH_Header header{};
    if (file->ReadAtBytes(&header, sizeof(header), 0) != sizeof(header) ||
        header.magic != FileUtil::MakeMagic('N', 'C', 'C', 'H') || !header.no_crypto) {
        LOG_ERROR(Service_FS, "{}: not a decrypted NCCH", path);
        return false;
    }
    const u64 end = std::max<u64>(u64{header.exefs_offset} + header.exefs_size,
                                  u64{header.romfs_offset} + header.romfs_size) *
                    MediaUnit;
    if (file->GetSize() < end) {
        LOG_ERROR(Service_FS, "{}: {} bytes, its sections end at {}", path, file->GetSize(), end);
        return false;
    }
    const auto check = [&](const char* what, u64 offset, u64 size, const u8* expected) {
        const auto digest = HashRange(*file, offset, size);
        if (!digest || std::memcmp(digest->data(), expected, digest->size()) != 0) {
            LOG_ERROR(Service_FS, "{}: its {} hash does not match", path, what);
            return false;
        }
        return true;
    };
    if (header.extended_header_size != 0 &&
        !check("extended header", sizeof(NCCH_Header), 0x400, header.extended_header_hash)) {
        return false;
    }
    if (header.exefs_size != 0 && header.exefs_hash_region_size != 0 &&
        !check("ExeFS", u64{header.exefs_offset} * MediaUnit,
               u64{header.exefs_hash_region_size} * MediaUnit, header.exefs_super_block_hash)) {
        return false;
    }
    if (header.romfs_size != 0 && header.romfs_hash_region_size != 0 &&
        !check("RomFS", u64{header.romfs_offset} * MediaUnit,
               u64{header.romfs_hash_region_size} * MediaUnit, header.romfs_super_block_hash)) {
        return false;
    }
    return true;
}

CiaDecryptStatus DecryptCia(const std::string& cia_path, const std::string& out_path,
                            bool compress, const CiaDecryptProgress& progress) {
    FileUtil::IOFile in(cia_path, "rb");
    if (!in.IsOpen()) {
        return CiaDecryptStatus::ErrorOpen;
    }
    CIAContainer container;
    if (container.Load(&in) != Loader::ResultStatus::Success) {
        return CiaDecryptStatus::ErrorInvalid;
    }
    const TitleMetadata& tmd = container.GetTitleMetadata();
    const auto record = MainContentRecord(tmd);
    if (!record) {
        return CiaDecryptStatus::ErrorInvalid;
    }
    const u64 offset = container.GetContentOffset(*record);
    const u64 size = container.GetContentSize(*record);
    const bool cbc = (tmd.GetContentTypeByIndex(*record) & TMDContentTypeFlag::Encrypted) != 0;
    if (size == 0 || size % CryptoPP::AES::BLOCKSIZE != 0 || offset + size > in.GetSize()) {
        return CiaDecryptStatus::ErrorInvalid;
    }
    LOG_INFO(Service_FS, "{}: title {:016X} v{}, content {} bytes at {:#x}, CBC layer {}",
             cia_path, tmd.GetTitleID(), tmd.GetTitleVersion(), size, offset, cbc);

    CryptoPP::CBC_Mode<CryptoPP::AES>::Decryption content_cipher;
    if (cbc) {
        const auto title_key = container.GetTicket().GetTitleKey();
        if (!title_key) {
            return CiaDecryptStatus::ErrorNoTitleKey;
        }
        const auto iv = tmd.GetContentCTRByIndex(*record);
        content_cipher.SetKeyWithIV(title_key->data(), title_key->size(), iv.data());
    }

    const std::string part_path = out_path + ".part";
    FileUtil::Delete(part_path);
    FileUtil::CreateFullPath(part_path);
    std::unique_ptr<FileUtil::IOFileBase> out =
        std::make_unique<FileUtil::IOFile>(part_path, "wb");
    if (!out->IsOpen()) {
        return CiaDecryptStatus::ErrorWrite;
    }
    if (compress) {
        out = std::make_unique<FileUtil::Z3DSWriteIOFile>(
            std::move(out), std::array<u8, 4>{'N', 'C', 'C', 'H'},
            FileUtil::Z3DSWriteIOFile::DEFAULT_FRAME_SIZE);
    }
    Service::AM::NCCHCryptoFile ncch(std::move(out));

    const auto fail = [&](CiaDecryptStatus status) {
        ncch.Close();
        FileUtil::Delete(part_path);
        LOG_ERROR(Service_FS, "{}: {}", cia_path, CiaDecryptStatusName(status));
        return status;
    };

    CryptoPP::SHA256 content_hash;
    std::vector<u8> buffer(ChunkSize);
    u64 done = 0;
    while (done < size) {
        const std::size_t want = static_cast<std::size_t>(std::min<u64>(size - done, ChunkSize));
        if (in.ReadAtBytes(buffer.data(), want, static_cast<std::size_t>(offset + done)) != want) {
            return fail(CiaDecryptStatus::ErrorOpen);
        }
        if (cbc) {
            content_cipher.ProcessData(buffer.data(), buffer.data(), want);
        }
        content_hash.Update(buffer.data(), want);
        if (done == 0) {
            // The first round holds the NCCH header: a content the common key did not decrypt
            // shows here already, before half a gigabyte is written.
            NCCH_Header header{};
            std::memcpy(&header, buffer.data(), std::min(want, sizeof(header)));
            if (header.magic != FileUtil::MakeMagic('N', 'C', 'C', 'H')) {
                return fail(cbc ? CiaDecryptStatus::ErrorTitleKey : CiaDecryptStatus::ErrorInvalid);
            }
        }
        ncch.Write(buffer.data(), want);
        if (ncch.IsError()) {
            // The first write parses the header and finds its keys.
            return fail(done == 0 ? CiaDecryptStatus::ErrorNcchKeys : CiaDecryptStatus::ErrorWrite);
        }
        done += want;
        if (progress && !progress(done, size)) {
            return fail(CiaDecryptStatus::Aborted);
        }
    }
    Sha256 digest;
    content_hash.Final(digest.data());
    if (std::memcmp(digest.data(), tmd.GetContentHashByIndex(*record).data(), digest.size()) != 0) {
        // A rebuilt CIA may carry its TMD from before; the NCCH's hashes below still decide.
        LOG_WARNING(Service_FS, "{}: the content does not match the TMD's hash", cia_path);
    }
    if (!ncch.Close()) {
        FileUtil::Delete(part_path);
        return CiaDecryptStatus::ErrorWrite;
    }
    if (!VerifyDecryptedNcch(part_path)) {
        FileUtil::Delete(part_path);
        return CiaDecryptStatus::ErrorVerify;
    }
    FileUtil::Delete(out_path);
    if (!FileUtil::Rename(part_path, out_path)) {
        FileUtil::Delete(part_path);
        return CiaDecryptStatus::ErrorWrite;
    }
    LOG_INFO(Service_FS, "{}: decrypted into {}", cia_path, out_path);
    return CiaDecryptStatus::Success;
}

} // namespace FileSys
