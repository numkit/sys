// src/fs_context.cpp
//
// FsContext — VirtualFS registry, script-origin stack, cwd, and path resolver.

#include <numkit/sys/fs_context.hpp>

#include <keel/algo.h>
#include <keel/exception.h>
#include <keel/format.h>
#include <keel/fs.h>
#include <keel/array.h>


namespace numkit::sys {

const FsContext &FsContext::defaultNative()
{
    static const FsContext sNative = []() {
        FsContext ctx;
        ctx.registerVirtualFS(keel::make_unique<NativeFS>());
        return ctx;
    }();
    return sNative;
}

// ── Registry ──────────────────────────────────────────────────

void FsContext::registerVirtualFS(keel::UniquePtr<VirtualFS> fs)
{
    if (!fs)
        return;
    keel::String n = fs->name();
    virtualFs_.put(keel::move(n), keel::move(fs));
}

VirtualFS *FsContext::findVirtualFS(keel::StringRef name) const
{
    const auto *it = virtualFs_.get(name);
    return it ? it->get() : nullptr;
}

// ── Script-origin stack ───────────────────────────────────────

void FsContext::pushScriptOrigin(keel::StringRef fsName)
{
    scriptOriginStack_.push_back({keel::String(fsName), keel::String{}, keel::String{}});
}

void FsContext::pushScriptOrigin(keel::StringRef fsName, keel::StringRef scriptDir)
{
    scriptOriginStack_.push_back({keel::String(fsName), keel::String(scriptDir), keel::String{}});
}

void FsContext::pushScriptOrigin(keel::StringRef fsName, keel::StringRef scriptDir,
                                 keel::StringRef scriptFile)
{
    auto hasPathSyntax = [](keel::StringRef p) noexcept {
        return p.find('/') != keel::kInvalidIndex
               || p.find('\\') != keel::kInvalidIndex
               || p.find(':') != keel::kInvalidIndex;
    };
    const keel::StringRef effFs = fsName.empty() ? keel::StringRef("native") : fsName;
    VirtualFS *vfs = findVirtualFS(effFs);

    keel::String canonDir;
    if (!scriptDir.empty()) {
        if (hasPathSyntax(scriptDir))
            canonDir = vfs ? vfs->canonicalPath(scriptDir) : keel::path_normalize(scriptDir);
        else
            canonDir = keel::String(scriptDir);
    }

    keel::String canonFile;
    if (!scriptFile.empty()) {
        if (hasPathSyntax(scriptFile))
            canonFile = vfs ? vfs->canonicalPath(scriptFile) : keel::path_normalize(scriptFile);
        else
            canonFile = keel::String(scriptFile);
    }

    scriptOriginStack_.push_back(
        {keel::String(fsName), keel::move(canonDir), keel::move(canonFile)});
}

void FsContext::popScriptOrigin()
{
    if (!scriptOriginStack_.empty())
        scriptOriginStack_.pop_back();
}

const keel::String *FsContext::currentScriptOrigin() const
{
    return scriptOriginStack_.empty() ? nullptr : &scriptOriginStack_.back().fsName;
}

const keel::String *FsContext::currentScriptDir() const
{
    return scriptOriginStack_.empty() ? nullptr : &scriptOriginStack_.back().scriptDir;
}

const keel::String *FsContext::currentScriptFile() const
{
    return scriptOriginStack_.empty() ? nullptr : &scriptOriginStack_.back().scriptFile;
}

// ── Path resolution ───────────────────────────────────────────

namespace {

struct FsSchemeSplit
{
    keel::StringRef scheme;
    keel::StringRef rest;
};

FsSchemeSplit splitFsScheme(
    keel::StringRef path,
    const keel::HashMap<keel::String, keel::UniquePtr<VirtualFS>> &fsMap)
{
    keel::usize colon = path.find(':');
    if (colon == keel::kInvalidIndex || colon < 2)
        return {keel::StringRef{}, path};
    keel::StringRef scheme = path.substr(0, colon);
    if (!fsMap.contains(scheme))
        return {keel::StringRef{}, path};
    return {scheme, path.substr(colon + 1)};
}

} // namespace

FsContext::ResolvedPath FsContext::resolvePath(keel::StringRef userPath) const
{
    // 1. Explicit scheme in the path wins.
    auto split = splitFsScheme(userPath, virtualFs_);
    if (!split.scheme.empty()) {
        auto *fs = findVirtualFS(split.scheme);
        if (!fs)
            throw keel::Exception(
                keel::format("unknown filesystem '{}' in path", split.scheme).c_str());
        return {fs, keel::String(split.rest)};
    }

    // 2. NUMKIT_FS env var selects the backend.
    keel::String fsName = envGetPrefixed("FS");
    if (fsName == "auto")
        fsName.clear();

    // 3. Fall back to script origin, then to "native".
    if (fsName.empty()) {
        if (auto *o = currentScriptOrigin())
            fsName = o->clone();
    }
    if (fsName.empty())
        fsName = keel::String::from("native");

    VirtualFS *fs = findVirtualFS(fsName);
    if (!fs)
        throw keel::Exception(
            keel::format("filesystem '{}' is not available", fsName).c_str());

    keel::String path(userPath);
    if (!keel::path_is_absolute(path.as_ref())) {
        keel::String cwdVal = !cwd_.empty() ? cwd_.clone() : envGetPrefixed("CWD");
        if (cwdVal.empty()) {
            if (auto *sdir = currentScriptDir()) {
                if (!sdir->empty()) cwdVal = sdir->clone();
            }
        }
        if (!cwdVal.empty())
            path = keel::path_join(cwdVal.as_ref(), path.as_ref());
    }
    if (!path.empty())
        path = keel::path_normalize(path.as_ref());

    return {fs, keel::move(path)};
}

// ── Engine file descriptor table ──────────────────────────────

keel::i32 FsContext::openFile(keel::StringRef userPath, keel::StringRef modeRaw)
{
    lastFopenError_.clear();

    keel::String modeNorm;
    modeNorm.reserve(modeRaw.size());
    for (keel::usize i = 0; i < modeRaw.size(); ++i) {
        const char ch = modeRaw[i];
        if (i > 0 && (ch == 'b' || ch == 't'))
            continue;
        modeNorm.push_back(ch);
    }
    const keel::StringRef modeView = modeNorm.as_ref();

    bool canRead = false, canWrite = false, appendOnly = false, truncate = false, seedBuffer = false;
    if      (modeView == "r")  { canRead = true;  seedBuffer = true; }
    else if (modeView.equals_ignore_ascii_case("w")) { canWrite = true; truncate = true; }
    else if (modeView.equals_ignore_ascii_case("a")) { canWrite = true; appendOnly = true; seedBuffer = true; }
    else if (modeView == "r+") { canRead = true;  canWrite = true; seedBuffer = true; }
    else if (modeView == "w+") { canRead = true;  canWrite = true; truncate = true; }
    else if (modeView == "a+") { canRead = true;  canWrite = true; appendOnly = true; seedBuffer = true; }
    else {
        lastFopenError_ = keel::String::from("Invalid permission specified");
        return -1;
    }

    ResolvedPath r;
    try {
        r = resolvePath(userPath);
    } catch (const std::exception &e) {
        lastFopenError_ = keel::String(e.what());
        return -1;
    }

    OpenFile f;
    f.path = r.path.clone();
    f.mode = keel::String(modeView);
    f.permission = keel::String(modeRaw);
    f.machineFmt = keel::String::from("ieee-le");
    f.fs = r.fs;
    f.forRead = canRead;
    f.forWrite = canWrite;
    f.appendOnly = appendOnly;

    const bool useNativeOsCwd = !keel::path_is_absolute(userPath)
        && cwd_.empty() && envGetPrefixed("CWD").empty()
        && r.fs == findVirtualFS("native");
    if (useNativeOsCwd && canWrite && modeView != "r+") {
        f.path = keel::String(userPath);
    }

    if (seedBuffer) {
        const bool requireExisting = (modeView == "r" || modeView == "r+");
        try {
            if (useNativeOsCwd && r.fs->exists(userPath)) {
                f.path = keel::String(userPath);
                f.buffer = r.fs->readFile(userPath);
            } else if (r.fs->exists(f.path)) {
                f.buffer = r.fs->readFile(f.path);
            } else if (requireExisting && !keel::path_is_absolute(userPath) && r.fs->exists(userPath)) {
                f.path = keel::String(userPath);
                f.buffer = r.fs->readFile(userPath);
            } else if (requireExisting) {
                lastFopenError_ = keel::String::from("No such file or directory");
                return -1;
            }
        } catch (const std::exception &e) {
            if (requireExisting) {
                lastFopenError_ = keel::String(e.what());
                return -1;
            }
            f.buffer.clear();
        }
    }
    if (truncate)
        f.buffer.clear();
    if (appendOnly)
        f.cursor = f.buffer.size();

    keel::i32 fid = 3;
    while (openFiles_.contains(fid))
        ++fid;
    openFiles_.put(fid, keel::move(f));
    return fid;
}

bool FsContext::closeFile(keel::i32 fid)
{
    auto *f = openFiles_.get(fid);
    if (!f)
        return false;

    bool ok = true;
    if (f->forWrite) {
        try {
            f->fs->writeFile(f->path, f->buffer);
        } catch (const std::exception &) {
            ok = false;
        }
    }
    openFiles_.remove(fid);
    return ok;
}

void FsContext::closeAllFiles()
{
    keel::Array<keel::i32> fids;
    fids.reserve(openFiles_.size());
    for (auto entry : openFiles_)
        fids.push_back(entry.key);
    for (keel::i32 fid : fids)
        closeFile(fid);
}

FsContext::OpenFile *FsContext::findFile(keel::i32 fid)
{
    return openFiles_.get(fid);
}

keel::Array<keel::i32> FsContext::openFileIds() const
{
    keel::Array<keel::i32> ids;
    ids.reserve(openFiles_.size());
    for (auto entry : openFiles_)
        ids.push_back(entry.key);
    keel::sort(ids);
    return ids;
}

} // namespace numkit::sys
