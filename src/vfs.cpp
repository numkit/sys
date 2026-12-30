// src/vfs.cpp
//
// Native filesystem implementation for VirtualFS backed by keel::fs_*.

#include <numkit/sys/vfs.hpp>

#include <keel/format.h>
#include <keel/exception.h>
#include <keel/fs.h>
#include <keel/array.h>

namespace numkit::sys {

keel::String VirtualFS::canonicalPath(keel::StringRef path) const
{
    return path.empty() ? keel::String{} : keel::path_normalize(path);
}

bool VirtualFS::sameFile(keel::StringRef a, keel::StringRef b) const noexcept
{
    if (a.empty() || b.empty())
        return false;
    return canonicalPath(a) == canonicalPath(b);
}

namespace {

void removeTreeVfs(VirtualFS &vfs, keel::StringRef path)
{
    auto st = vfs.stat(path);
    if (!st) return;
    if (st->kind == FileStat::Kind::Directory) {
        auto entries = vfs.listDir(path);
        for (const auto &e : entries) {
            if (e.name == "." || e.name == "..") continue;
            const keel::String child = keel::path_join(path, e.name.as_ref());
            removeTreeVfs(vfs, child.as_ref());
        }
        vfs.rmdir(path);
    } else {
        vfs.unlink(path);
    }
}

} // namespace

void VirtualFS::copy(keel::StringRef src, keel::StringRef dst, bool overwrite)
{
    auto st = stat(src);
    if (!st)
        throw keel::Exception(keel::format("{}: source '{}' does not exist", name(), src).c_str());
    if (sameFile(src, dst))
        return;
    if (!overwrite && exists(dst))
        throw keel::Exception(keel::format("{}: destination '{}' already exists", name(), dst).c_str());
    if (st->kind == FileStat::Kind::Directory) {
        mkdir(dst);
        auto entries = listDir(src);
        for (const auto &e : entries) {
            if (e.name == "." || e.name == "..") continue;
            const keel::String csrc = keel::path_join(src, e.name.as_ref());
            const keel::String cdst = keel::path_join(dst, e.name.as_ref());
            copy(csrc.as_ref(), cdst.as_ref(), overwrite);
        }
        return;
    }
    writeFileBytes(dst, readFileBytes(src));
}

void VirtualFS::move(keel::StringRef src, keel::StringRef dst)
{
    if (sameFile(src, dst))
        return;
    copy(src, dst, true);
    removeTreeVfs(*this, src);
}

void VirtualFS::touch(keel::StringRef path)
{
    if (!exists(path))
        writeFile(path, "");
    else
        writeFileBytes(path, readFileBytes(path));
}

keel::String NativeFS::readFile(keel::StringRef path)
{
    auto res = keel::fs_read_text(path);
    if (res.is_err())
        throw keel::Exception(keel::format("cannot open '{}' for reading", path).c_str());
    return keel::move(res.value());
}

keel::UniquePtr<keel::ByteReader> NativeFS::openRead(keel::StringRef path)
{
    auto res = keel::FileReader::open(path);
    if (res.is_err())
        throw keel::Exception(keel::format("cannot open '{}' for reading", path).c_str());
    return keel::make_unique<keel::FileReader>(keel::move(res.value()));
}

void NativeFS::writeFile(keel::StringRef path, keel::StringRef content)
{
    keel::Error err = keel::fs_write_text(path, content);
    if (err.is_err())
        throw keel::Exception(keel::format("cannot open '{}' for writing", path).c_str());
    keel::discard(keel::fs_set_mtime_now(path));
}

bool NativeFS::exists(keel::StringRef path)
{
    return keel::fs_exists(path);
}

keel::Array<DirEntry> NativeFS::listDir(keel::StringRef path)
{
    keel::Array<DirEntry> out;
    keel::Error err = keel::fs_read_dir(path, [&](const keel::DirEntry &de) {
        DirEntry e;
        e.name = keel::String(de.name);
        e.isDirectory = de.is_dir;
        out.push_back(keel::move(e));
        return true;
    });
    if (err.is_err()) {
        const keel::StringRef msg = keel::error_message(err);
        throw keel::Exception(
            keel::format("cannot list directory '{}': {}", path, msg).c_str());
    }
    return out;
}

keel::Optional<FileStat> NativeFS::stat(keel::StringRef path)
{
    auto res = keel::fs_stat(path);
    if (res.is_err())
        return keel::kNullOpt;

    const keel::FileStat &st = res.value();
    FileStat out{};
    if (st.is_dir) {
        out.kind = FileStat::Kind::Directory;
        out.size = 0;
    } else if (st.is_file) {
        out.kind = FileStat::Kind::File;
        out.size = keel::as<keel::i64>(st.size);
    } else {
        out.kind = FileStat::Kind::Other;
    }
    out.mtimeNs = st.mtime_ns;
    out.mtime = st.mtime_ns / 1000000000LL;
    return out;
}

void NativeFS::mkdir(keel::StringRef path)
{
    keel::Error err = keel::fs_create_dirs(path);
    if (err.is_err()) {
        const keel::StringRef msg = keel::error_message(err);
        throw keel::Exception(keel::format("cannot mkdir '{}': {}", path, msg).c_str());
    }
}

void NativeFS::rmdir(keel::StringRef path)
{
    auto st = keel::fs_stat(path);
    if (st.is_err() || !st.value().is_dir)
        throw keel::Exception(
            keel::format("cannot rmdir '{}': not a directory or absent", path).c_str());
    keel::Error err = keel::fs_remove(path);
    if (err.is_err()) {
        const keel::StringRef msg = keel::error_message(err);
        throw keel::Exception(keel::format("cannot rmdir '{}': {}", path, msg).c_str());
    }
}

void NativeFS::unlink(keel::StringRef path)
{
    auto st = keel::fs_stat(path);
    if (st.is_err() || st.value().is_dir)
        throw keel::Exception(
            keel::format("cannot delete '{}': absent or directory", path).c_str());
    keel::Error err = keel::fs_remove(path);
    if (err.is_err()) {
        const keel::StringRef msg = keel::error_message(err);
        throw keel::Exception(keel::format("cannot delete '{}': {}", path, msg).c_str());
    }
}

keel::String NativeFS::tempArea()
{
    auto res = keel::fs_temp_dir();
    if (res.is_err()) return {};
    return keel::move(res.value());
}

keel::String NativeFS::cwd()
{
    auto res = keel::fs_current_dir();
    if (res.is_err()) return {};
    return keel::move(res.value());
}

keel::String NativeFS::canonicalPath(keel::StringRef path) const
{
    const keel::StringRef trimmed = path.trim();
    if (trimmed.empty())
        return {};
    auto rp = keel::fs_realpath(trimmed);
    if (rp.is_ok())
        return keel::path_normalize(rp.value().as_ref());
    auto wc = keel::fs_weakly_canonical(trimmed);
    if (wc.is_ok())
        return keel::path_normalize(wc.value().as_ref());
    return keel::path_normalize(trimmed);
}

bool NativeFS::sameFile(keel::StringRef a, keel::StringRef b) const noexcept
{
    if (a.empty() || b.empty())
        return false;
    return keel::fs_same_file(a, b);
}

void NativeFS::copy(keel::StringRef src, keel::StringRef dst, bool overwrite)
{
    if (!keel::fs_exists(src))
        throw keel::Exception(keel::format("cannot copy '{}': not found", src).c_str());
    if (keel::fs_same_file(src, dst))
        return;
    if (!overwrite && keel::fs_exists(dst))
        throw keel::Exception(keel::format("cannot copy to '{}': destination exists", dst).c_str());
    keel::Error err = keel::fs_is_dir(src)
        ? keel::fs_copy_tree(src, dst, keel::CopyTreeOptions{.overwrite_existing = overwrite})
        : keel::fs_copy_file(src, dst);
    if (err.is_err())
        throw keel::Exception(keel::format("cannot copy '{}' to '{}': {}", src, dst, keel::error_message(err)).c_str());
}

void NativeFS::move(keel::StringRef src, keel::StringRef dst)
{
    if (!keel::fs_exists(src))
        throw keel::Exception(keel::format("cannot move '{}': not found", src).c_str());
    if (keel::fs_same_file(src, dst))
        return;
    if (keel::fs_is_file(src) && keel::fs_is_file(dst))
        keel::discard(keel::fs_remove(dst));
    keel::Error err = keel::fs_move(src, dst);
    if (err.is_err())
        throw keel::Exception(keel::format("cannot move '{}' to '{}': {}", src, dst, keel::error_message(err)).c_str());
}

void NativeFS::touch(keel::StringRef path)
{
    if (!keel::fs_exists(path)) {
        keel::Error err = keel::fs_write_file(path, keel::ByteRef{});
        if (err.is_err())
            throw keel::Exception(keel::format("cannot touch '{}': {}", path, keel::error_message(err)).c_str());
        return;
    }
    keel::Error err = keel::fs_set_mtime_now(path);
    if (err.is_err())
        throw keel::Exception(keel::format("cannot touch '{}': {}", path, keel::error_message(err)).c_str());
}

keel::Optional<DiskSpaceInfo> NativeFS::diskSpace(keel::StringRef path)
{
    auto res = keel::fs_disk_space(path);
    if (res.is_err())
        return keel::kNullOpt;
    return DiskSpaceInfo{res->total_bytes, res->free_bytes, res->available_bytes};
}

} // namespace numkit::sys
