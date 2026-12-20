// tests/process_test.cpp
#include <numkit/sys/process.hpp>
#include <keel/fs.h>
#include <gtest/gtest.h>

using namespace numkit::sys;

TEST(ProcessTest, DetectsStandardCommands)
{
#ifdef _WIN32
    EXPECT_TRUE(isCommandAvailable("cmd"));
    EXPECT_TRUE(isCommandAvailable("where"));
#else
    EXPECT_TRUE(isCommandAvailable("sh"));
    EXPECT_TRUE(isCommandAvailable("ls"));
#endif
    EXPECT_FALSE(isCommandAvailable("numkit_non_existent_cmd_abcdef_9999"));
}

TEST(ProcessTest, RunsCommandAndCapturesOutput)
{
#ifdef _WIN32
    auto res = runProcess("cmd.exe /c echo hello_numkit_process");
#else
    auto res = runProcess("echo hello_numkit_process");
#endif

    EXPECT_TRUE(res.ok());
    EXPECT_EQ(res.exitCode, 0);
    EXPECT_TRUE(res.output.contains("hello_numkit_process"));
}

TEST(ProcessTest, CapturesFailureExitCode)
{
#ifdef _WIN32
    auto res = runProcess("cmd.exe /c exit 42");
    EXPECT_FALSE(res.ok());
    EXPECT_EQ(res.exitCode, 42);
#else
    auto res = runProcess("sh -c 'exit 42'");
    EXPECT_FALSE(res.ok());
    EXPECT_EQ(res.exitCode, 42);
#endif
}

TEST(ProcessTest, EmptyCommandIsNoOp)
{
    auto res = runProcess("");
    EXPECT_TRUE(res.ok());
    EXPECT_EQ(res.exitCode, 0);
    EXPECT_TRUE(res.output.empty());
}

TEST(ProcessTest, RespectsExplicitCwdWithoutChangingHostCwd)
{
    auto hostBefore = keel::fs_current_dir();
    ASSERT_TRUE(hostBefore.is_ok());

    auto tmpRes = keel::fs_create_temp_dir("nk_proc_cwd_");
    ASSERT_TRUE(tmpRes.is_ok());
    const keel::String tmpDir = keel::path_normalize(tmpRes.value().as_ref());

#ifdef _WIN32
    auto res = runProcess("cd", tmpDir.as_ref(), {});
#else
    auto res = runProcess("pwd", tmpDir.as_ref(), {});
#endif
    EXPECT_TRUE(res.ok()) << res.output.c_str();
    keel::StringRef childCwd = res.output.as_ref();
    while (!childCwd.empty() && (childCwd.back() == '\r' || childCwd.back() == '\n' || childCwd.back() == ' ' || childCwd.back() == '\t'))
        childCwd = childCwd.substr(0, childCwd.size() - 1u);
    const keel::String normChild = keel::path_normalize(childCwd);
#ifdef _WIN32
    EXPECT_TRUE(normChild.equals_ignore_ascii_case(tmpDir.as_ref()))
        << "child=" << normChild.c_str() << " expected=" << tmpDir.c_str();
#else
    EXPECT_EQ(normChild, tmpDir);
#endif

    auto hostAfter = keel::fs_current_dir();
    ASSERT_TRUE(hostAfter.is_ok());
    EXPECT_EQ(keel::path_normalize(hostAfter.value().as_ref()),
              keel::path_normalize(hostBefore.value().as_ref()));

    keel::discard(keel::fs_remove_all(tmpDir.as_ref()));
}

TEST(ProcessTest, RespectsExplicitEnvOverrides)
{
    const keel::ProcessEnvVar envVars[] = {
        {"NUMKIT_TEST_PROC_VAR", "hello_env_42"},
    };
#ifdef _WIN32
    auto res = runProcess("echo %NUMKIT_TEST_PROC_VAR%", {}, envVars);
#else
    auto res = runProcess("echo \"$NUMKIT_TEST_PROC_VAR\"", {}, envVars);
#endif
    EXPECT_TRUE(res.ok()) << res.output.c_str();
    EXPECT_TRUE(res.output.contains("hello_env_42")) << res.output.c_str();
}
