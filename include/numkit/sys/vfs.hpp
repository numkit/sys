// include/numkit/sys/vfs.hpp
//
// Unified filesystem abstraction for NumKit.
#pragma once

#include <keel/array.h>
#include <keel/exception.h>
#include <keel/core.h>
#include <keel/format.h>
#include <keel/function.h>
#include <keel/io.h>
#include <keel/optional.h>
#include <keel/smart_ptr.h>
#include <keel/string.h>


namespace numkit::sys {

// Owning ByteReader backed by an in-memory keel::String buffer (used as default VirtualFS::openRead fallback).
class OwnedMemoryReader final : public keel::ByteReader
{
public:
    explicit OwnedMemoryReader(keel::String bytes) noexcept : data_(keel::move(bytes)) {}

    [[nodiscard]] keel::u64 size() const noexcept override
    {
        return keel::as<keel::u64>(data_.size());
    }

    [[nodiscard]] keel::Result<keel::usize> read_at(keel::u64 offset,
                                                    keel::MutArrayRef<keel::u8> buf) const noexcept override
    {
        if (buf.empty() || offset >= keel::as<keel::u64>(data_.size()))
            return keel::usize{0};
        const keel::usize off = keel::as<keel::usize>(offset);
        const keel::usize avail = data_.size() - off;
        const keel::usize n = (buf.size() < avail) ? buf.size() : avail;
        keel::mem_copy(buf.data(), data_.data() + off, n);
        return n;
    }

    [[nodiscard]] keel::ArrayRef<keel::u8> contiguous_view() const noexcept override
    {
        return keel::ArrayRef<keel::u8>(
            reinterpret_cast<const keel::u8 *>(data_.data()), data_.size());
    }

private:
    keel::String data_;
};

struct DirEntry
{
    keel::String name;       // basename only (no path prefix)
    bool isDirectory = false;
};

struct FileStat
{
    keel::i64 size = 0;      // bytes (0 for directories)
    keel::i64 mtime = 0;     // last-modified time, seconds since epoch
    keel::i64 mtimeNs = 0;   // high-resolution mtime in nanoseconds since epoch
    enum class Kind { File, Directory, Other };
    Kind kind = Kind::Other;
};

struct DiskSpaceInfo
{
    keel::u64 totalBytes = 0;
    keel::u64 freeBytes = 0;
    keel::u64 availableBytes = 0;
};

class VirtualFS
{
public:
    virtual ~VirtualFS() = default;

    virtual keel::String readFile(keel::StringRef path) = 0;
    virtual void writeFile(keel::StringRef path, keel::StringRef content) = 0;
    virtual bool exists(keel::StringRef path) = 0;

    virtual keel::String readFileBytes(keel::StringRef path) { return readFile(path); }

    // Opens a random-access read stream for `path` without necessarily loading the whole file into memory.
    // Default implementation wraps `readFileBytes(path)` in an `OwnedMemoryReader` for virtual filesystems.
    virtual keel::UniquePtr<keel::ByteReader> openRead(keel::StringRef path)
    {
        return keel::make_unique<OwnedMemoryReader>(readFileBytes(path));
    }

    virtual void writeFileBytes(keel::StringRef path, keel::StringRef bytes)
    {
        writeFile(path, bytes);
    }

    virtual keel::String name() const = 0;

    virtual keel::Array<DirEntry> listDir(keel::StringRef /*path*/)
    {
        throw keel::Exception(keel::format("{}: listDir not supported", name()).c_str());
    }

    virtual keel::Optional<FileStat> stat(keel::StringRef /*path*/)
    {
        return keel::kNullOpt;
    }

    virtual void mkdir(keel::StringRef /*path*/)
    {
        throw keel::Exception(keel::format("{}: mkdir not supported", name()).c_str());
    }

    virtual void rmdir(keel::StringRef /*path*/)
    {
        throw keel::Exception(keel::format("{}: rmdir not supported", name()).c_str());
    }

    virtual void unlink(keel::StringRef /*path*/)
    {
        throw keel::Exception(keel::format("{}: unlink not supported", name()).c_str());
    }

    virtual keel::String tempArea()
    {
        return {};
    }

    virtual keel::String cwd()
    {
        return {};
    }

    virtual keel::String canonicalPath(keel::StringRef path) const;
    virtual bool sameFile(keel::StringRef a, keel::StringRef b) const noexcept;

    virtual void copy(keel::StringRef src, keel::StringRef dst, bool overwrite = true);
    virtual void move(keel::StringRef src, keel::StringRef dst);
    virtual void touch(keel::StringRef path);
    virtual keel::Optional<DiskSpaceInfo> diskSpace(keel::StringRef /*path*/) { return keel::kNullOpt; }
};

// ── NativeFS — backed by keel::fs_* ──
class NativeFS final : public VirtualFS
{
public:
    keel::String readFile(keel::StringRef path) override;
    keel::UniquePtr<keel::ByteReader> openRead(keel::StringRef path) override;
    void writeFile(keel::StringRef path, keel::StringRef content) override;
    bool exists(keel::StringRef path) override;
    keel::String name() const override { return keel::String::from("native"); }

    keel::Array<DirEntry> listDir(keel::StringRef path) override;
    keel::Optional<FileStat> stat(keel::StringRef path) override;
    void mkdir(keel::StringRef path) override;
    void rmdir(keel::StringRef path) override;
    void unlink(keel::StringRef path) override;
    keel::String tempArea() override;
    keel::String cwd() override;
    keel::String canonicalPath(keel::StringRef path) const override;
    bool sameFile(keel::StringRef a, keel::StringRef b) const noexcept override;
    void copy(keel::StringRef src, keel::StringRef dst, bool overwrite = true) override;
    void move(keel::StringRef src, keel::StringRef dst) override;
    void touch(keel::StringRef path) override;
    keel::Optional<DiskSpaceInfo> diskSpace(keel::StringRef path) override;
};

// ── CallbackFS — delegates to keel::Function hooks (WASM / browser bridge) ──
class CallbackFS final : public VirtualFS
{
public:
    using ReadFunc = keel::Function<keel::String(keel::StringRef)>;
    using WriteFunc = keel::Function<void(keel::StringRef, keel::StringRef)>;
    using ExistsFunc = keel::Function<bool(keel::StringRef)>;
    using ReadBytesFunc = keel::Function<keel::String(keel::StringRef)>;
    using OpenReadFunc = keel::Function<keel::UniquePtr<keel::ByteReader>(keel::StringRef)>;
    using WriteBytesFunc = keel::Function<void(keel::StringRef, keel::StringRef)>;

    using ListDirFunc = keel::Function<keel::Array<DirEntry>(keel::StringRef)>;
    using StatFunc = keel::Function<keel::Optional<FileStat>(keel::StringRef)>;
    using MkdirFunc = keel::Function<void(keel::StringRef)>;
    using RmdirFunc = keel::Function<void(keel::StringRef)>;
    using UnlinkFunc = keel::Function<void(keel::StringRef)>;
    using TempAreaFunc = keel::Function<keel::String()>;
    using CwdFunc = keel::Function<keel::String()>;
    using CanonicalPathFunc = keel::Function<keel::String(keel::StringRef)>;
    using SameFileFunc = keel::Function<bool(keel::StringRef, keel::StringRef)>;
    using CopyFunc = keel::Function<void(keel::StringRef, keel::StringRef, bool)>;
    using MoveFunc = keel::Function<void(keel::StringRef, keel::StringRef)>;
    using TouchFunc = keel::Function<void(keel::StringRef)>;
    using DiskSpaceFunc = keel::Function<keel::Optional<DiskSpaceInfo>(keel::StringRef)>;

    CallbackFS(keel::StringRef n, ReadFunc r, WriteFunc w, ExistsFunc e)
        : name_(n)
        , read_(keel::move(r))
        , write_(keel::move(w))
        , exists_(keel::move(e))
    {}

    keel::String readFile(keel::StringRef path) override
    {
        if (!read_)
            throw keel::Exception(keel::format("{}: read hook not installed", name_).c_str());
        return read_(path);
    }
    void writeFile(keel::StringRef path, keel::StringRef content) override
    {
        if (!write_)
            throw keel::Exception(keel::format("{}: write hook not installed", name_).c_str());
        write_(path, content);
    }
    bool exists(keel::StringRef path) override { return exists_ ? exists_(path) : false; }
    keel::String name() const override { return name_.clone(); }

    void setReadBytes(ReadBytesFunc f) { readBytes_ = keel::move(f); }
    keel::String readFileBytes(keel::StringRef path) override
    {
        if (readBytes_) return readBytes_(path);
        return readFile(path);
    }

    void setOpenRead(OpenReadFunc f) { openRead_ = keel::move(f); }
    keel::UniquePtr<keel::ByteReader> openRead(keel::StringRef path) override
    {
        if (openRead_) return openRead_(path);
        return VirtualFS::openRead(path);
    }

    void setWriteBytes(WriteBytesFunc f) { writeBytes_ = keel::move(f); }
    void writeFileBytes(keel::StringRef path, keel::StringRef bytes) override
    {
        if (writeBytes_) { writeBytes_(path, bytes); return; }
        writeFile(path, bytes);
    }

    void setListDir(ListDirFunc f) { listDir_ = keel::move(f); }
    void setStat(StatFunc f) { stat_ = keel::move(f); }
    void setMkdir(MkdirFunc f) { mkdir_ = keel::move(f); }
    void setRmdir(RmdirFunc f) { rmdir_ = keel::move(f); }
    void setUnlink(UnlinkFunc f) { unlink_ = keel::move(f); }
    void setTempArea(TempAreaFunc f) { tempArea_ = keel::move(f); }
    void setCwd(CwdFunc f) { cwd_ = keel::move(f); }
    void setCanonicalPath(CanonicalPathFunc f) { canonicalPath_ = keel::move(f); }
    void setSameFile(SameFileFunc f) { sameFile_ = keel::move(f); }
    void setCopy(CopyFunc f) { copy_ = keel::move(f); }
    void setMove(MoveFunc f) { move_ = keel::move(f); }
    void setTouch(TouchFunc f) { touch_ = keel::move(f); }
    void setDiskSpace(DiskSpaceFunc f) { diskSpace_ = keel::move(f); }

    keel::Array<DirEntry> listDir(keel::StringRef path) override
    {
        if (listDir_) return listDir_(path);
        return VirtualFS::listDir(path);
    }
    keel::Optional<FileStat> stat(keel::StringRef path) override
    {
        if (stat_) return stat_(path);
        return keel::kNullOpt;
    }
    void mkdir(keel::StringRef path) override
    {
        if (mkdir_) { mkdir_(path); return; }
        VirtualFS::mkdir(path);
    }
    void rmdir(keel::StringRef path) override
    {
        if (rmdir_) { rmdir_(path); return; }
        VirtualFS::rmdir(path);
    }
    void unlink(keel::StringRef path) override
    {
        if (unlink_) { unlink_(path); return; }
        VirtualFS::unlink(path);
    }
    keel::String tempArea() override
    {
        return tempArea_ ? tempArea_() : keel::String{};
    }
    keel::String cwd() override
    {
        return cwd_ ? cwd_() : keel::String{};
    }
    keel::String canonicalPath(keel::StringRef path) const override
    {
        return canonicalPath_ ? canonicalPath_(path) : VirtualFS::canonicalPath(path);
    }
    bool sameFile(keel::StringRef a, keel::StringRef b) const noexcept override
    {
        return sameFile_ ? sameFile_(a, b) : VirtualFS::sameFile(a, b);
    }
    void copy(keel::StringRef src, keel::StringRef dst, bool overwrite = true) override
    {
        if (copy_) { copy_(src, dst, overwrite); return; }
        VirtualFS::copy(src, dst, overwrite);
    }
    void move(keel::StringRef src, keel::StringRef dst) override
    {
        if (move_) { move_(src, dst); return; }
        VirtualFS::move(src, dst);
    }
    void touch(keel::StringRef path) override
    {
        if (touch_) { touch_(path); return; }
        VirtualFS::touch(path);
    }
    keel::Optional<DiskSpaceInfo> diskSpace(keel::StringRef path) override
    {
        return diskSpace_ ? diskSpace_(path) : VirtualFS::diskSpace(path);
    }

private:
    keel::String name_;
    ReadFunc read_;
    WriteFunc write_;
    ExistsFunc exists_;
    ReadBytesFunc readBytes_;
    OpenReadFunc openRead_;
    WriteBytesFunc writeBytes_;
    ListDirFunc listDir_;
    StatFunc stat_;
    MkdirFunc mkdir_;
    RmdirFunc rmdir_;
    UnlinkFunc unlink_;
    TempAreaFunc tempArea_;
    CwdFunc cwd_;
    CanonicalPathFunc canonicalPath_;
    SameFileFunc sameFile_;
    CopyFunc copy_;
    MoveFunc move_;
    TouchFunc touch_;
    DiskSpaceFunc diskSpace_;
};

} // namespace numkit::sys

namespace numkit {
    using sys::DirEntry;
    using sys::FileStat;
    using sys::DiskSpaceInfo;
    using sys::VirtualFS;
    using sys::NativeFS;
    using sys::CallbackFS;
} // namespace numkit
