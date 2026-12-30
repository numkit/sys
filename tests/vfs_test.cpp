// tests/vfs_test.cpp
#include <numkit/sys/vfs.hpp>
#include <numkit/sys/fs_context.hpp>
#include <keel/format.h>
#include <gtest/gtest.h>

using namespace numkit::sys;

TEST(VfsTest, NativeFSReadWriteExists)
{
    NativeFS fs;
    keel::String tmpDir = fs.tempArea();
    ASSERT_FALSE(tmpDir.empty());

    keel::String testFile = keel::format("{}/numkit_vfs_test.txt", tmpDir);
    keel::String sample = keel::String::from("NumKit Sys VFS Unit Test Content\n");

    fs.writeFile(testFile, sample);
    EXPECT_TRUE(fs.exists(testFile));

    keel::String readBack = fs.readFile(testFile);
    EXPECT_EQ(readBack, sample);

    auto statInfo = fs.stat(testFile);
    ASSERT_TRUE(statInfo.has_value());
    EXPECT_EQ(statInfo->kind, FileStat::Kind::File);
    EXPECT_EQ(statInfo->size, static_cast<keel::i64>(sample.size()));

    fs.unlink(testFile);
    EXPECT_FALSE(fs.exists(testFile));
}

TEST(VfsTest, FsContextPathResolution)
{
    FsContext ctx;
    ctx.registerVirtualFS(keel::make_unique<NativeFS>());

    auto resolved = ctx.resolvePath("native:/test/path.txt");
    ASSERT_NE(resolved.fs, nullptr);
    EXPECT_EQ(resolved.fs->name(), "native");
}

TEST(VfsTest, FsContextLexicalDotDotNormalization)
{
    FsContext ctx;
    ctx.registerVirtualFS(keel::make_unique<NativeFS>());
    ctx.setCwd("C:/work/project/subdir");

    auto sibling = ctx.resolvePath("../helpers/fn.m");
    EXPECT_EQ(sibling.path, "C:/work/project/helpers/fn.m");

    auto parentOnly = ctx.resolvePath("..");
    EXPECT_EQ(parentOnly.path, "C:/work/project");

    auto dotted = ctx.resolvePath("./a/./b/../c");
    EXPECT_EQ(dotted.path, "C:/work/project/subdir/a/c");
}

TEST(VfsTest, NativeFSCopyMoveTouchDiskSpace)
{
    NativeFS fs;
    keel::String tmpDir = fs.tempArea();
    ASSERT_FALSE(tmpDir.empty());

    keel::String workDir = keel::format("{}/numkit_vfs_ops_test", tmpDir);
    if (fs.exists(workDir)) {
        // Best-effort cleanup if leftover
        auto sub = keel::format("{}/moved.txt", workDir);
        if (fs.exists(sub)) fs.unlink(sub);
        auto cp = keel::format("{}/copy.txt", workDir);
        if (fs.exists(cp)) fs.unlink(cp);
        auto orig = keel::format("{}/orig.txt", workDir);
        if (fs.exists(orig)) fs.unlink(orig);
        fs.rmdir(workDir);
    }
    fs.mkdir(workDir);

    keel::String fOrig = keel::format("{}/orig.txt", workDir);
    keel::String fCopy = keel::format("{}/copy.txt", workDir);
    keel::String fMoved = keel::format("{}/moved.txt", workDir);

    fs.touch(fOrig);
    EXPECT_TRUE(fs.exists(fOrig));
    fs.writeFile(fOrig, "payload-42");

    fs.copy(fOrig, fCopy);
    EXPECT_TRUE(fs.exists(fCopy));
    EXPECT_EQ(fs.readFile(fCopy), "payload-42");

    fs.move(fCopy, fMoved);
    EXPECT_FALSE(fs.exists(fCopy));
    EXPECT_TRUE(fs.exists(fMoved));
    EXPECT_EQ(fs.readFile(fMoved), "payload-42");

    auto ds = fs.diskSpace(workDir);
    ASSERT_TRUE(ds.has_value());
    EXPECT_GT(ds->totalBytes, 0ULL);

    fs.unlink(fOrig);
    fs.unlink(fMoved);
    fs.rmdir(workDir);
}
