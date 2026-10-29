/**
 * (c) 2013 by Mega Limited, Auckland, New Zealand
 *
 * This file is part of MEGAcmd.
 *
 * MEGAcmd is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 * @copyright Simplified (2-clause) BSD License.
 *
 * You should have received a copy of the license along with this
 * program.
 */
#ifdef WITH_FUSE

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <thread>

#include "TestUtils.h"
#include "MegaCmdTestingTools.h"

namespace fs = std::filesystem;

class FuseTests : public NOINTERACTIVELoggedInTest
{
    SelfDeletingTmpFolder mTmpDir;
#ifdef _WIN32
    TestInstrumentsEnvVarGuard mEnvGuard{"MEGACMD_FUSE_ALLOW_LOCAL_PATHS", "1"};
#endif
    void SetUp() override
    {
        NOINTERACTIVELoggedInTest::SetUp();
        TearDown();

        auto result = executeInClient({"mkdir", "-p", mountDirCloud() + "/"}).ok();
        ASSERT_TRUE(result);

        result = fs::create_directory(mountDirLocal());

        ASSERT_TRUE(result);
    }

    void TearDown() override
    {
        removeAllMounts();
    }

protected:
    void removeAllMounts()
    {
        auto result = executeInClient({"fuse-show"});
        ASSERT_TRUE(result.ok());

        auto lines = splitByNewline(result.out());
        for (size_t i = 1; i < lines.size(); ++i)
        {
            if (lines[i].empty())
            {
                // The table ends at the blank line. The cache size and the usage hint follow it.
                break;
            }

            auto words = megacmd::split(lines[i], " ");
            ASSERT_TRUE(!words.empty());

            const std::string mountId = words[0];

            auto result = executeInClient({"fuse-disable", "--", mountId});
            ASSERT_TRUE(result.ok()) << "Could not disable mount " << mountId;

            result = executeInClient({"fuse-remove", "--", mountId});
            ASSERT_TRUE(result.ok()) << "Could not remove mount " << mountId;
        }
    }

    fs::path tmpDirPath() const
    {
        return mTmpDir.path();
    }

    fs::path mountDirLocalPath() const
    {
        return tmpDirPath() / "tests_integration_mount_dir";
    }

    std::string mountDirLocal() const
    {
        return mountDirLocalPath().string();
    }

    std::string mountDirCloud() const
    {
        return "/tests_integration_mount_dir";
    }

    std::string qw(const std::string& str) // quote wrap
    {
        return "\"" + str + "\"";
    }

    // The SDK refuses mount requests from its own process, and this binary hosts the server,
    // so the copy runs in a child process.
    bool copyFromMount(const fs::path& from, const fs::path& to)
    {
#ifdef _WIN32
        const std::string command = "copy /b /y " + qw(from.string()) + " " + qw(to.string()) + " >NUL 2>&1";
#else
        const std::string command = "cp " + qw(from.string()) + " " + qw(to.string()) + " 2>/dev/null";
#endif
        return std::system(command.c_str()) == 0;
    }
};

TEST_F(FuseTests, NoMounts)
{
    auto result = executeInClient({"fuse-show"});
    ASSERT_TRUE(result.ok());
    EXPECT_THAT(result.out(), testing::HasSubstr("There are no mounts"));
}

TEST_F(FuseTests, AddAndRemoveMount)
{
#ifdef WIN32
    // Windows expects mount dir to not exist
    fs::remove_all(mountDirLocal());
#endif
    auto result = executeInClient({"fuse-add", "--disabled", mountDirLocal(), mountDirCloud()});
    ASSERT_TRUE(result.ok());
    EXPECT_THAT(result.out(), testing::HasSubstr("Added a new mount from " + qw(mountDirLocal()) + " to " + qw(mountDirCloud())));

    result = executeInClient({"fuse-show", "--disable-path-collapse"});
    ASSERT_TRUE(result.ok());
    EXPECT_THAT(result.out(), testing::Not(testing::HasSubstr("There are no mounts")));
    EXPECT_THAT(result.out(), testing::HasSubstr(mountDirLocal()));
    EXPECT_THAT(result.out(), testing::HasSubstr(mountDirCloud()));

    result = executeInClient({"fuse-show", "--only-enabled"});
    ASSERT_TRUE(result.ok());
    EXPECT_THAT(result.out(), testing::HasSubstr("There are no mounts"));

    result = executeInClient({"fuse-show", mountDirLocal()});
    ASSERT_TRUE(result.ok());
    EXPECT_THAT(result.out(), testing::ContainsRegex("Enabled:\\s*NO"));

    result = executeInClient({"fuse-remove", mountDirLocal()});
    ASSERT_TRUE(result.ok());
    EXPECT_THAT(result.out(), testing::HasSubstr("Removed mount"));
    EXPECT_THAT(result.out(), testing::HasSubstr("on " + qw(mountDirLocal())));
}

TEST_F(FuseTests, AddMountEnabled)
{
#ifdef WIN32
    // Windows expects mount dir to not exist
    fs::remove_all(mountDirLocal());
#endif
    auto result = executeInClient({"fuse-add", mountDirLocal(), mountDirCloud()});
    ASSERT_TRUE(result.ok());
    EXPECT_THAT(result.out(), testing::HasSubstr("Added a new mount from " + qw(mountDirLocal()) + " to " + qw(mountDirCloud())));
    EXPECT_THAT(result.out(), testing::HasSubstr("Enabled mount"));

    result = executeInClient({"fuse-show", mountDirLocal()});
    ASSERT_TRUE(result.ok());
    EXPECT_THAT(result.out(), testing::ContainsRegex("Enabled:\\s*YES"));

    result = executeInClient({"fuse-disable", mountDirLocal()});
    ASSERT_TRUE(result.ok());
    EXPECT_THAT(result.out(), testing::HasSubstr("Disabled mount"));
    EXPECT_THAT(result.out(), testing::HasSubstr("on " + qw(mountDirLocal())));

    result = executeInClient({"fuse-remove", mountDirLocal()});
    ASSERT_TRUE(result.ok());
    EXPECT_THAT(result.out(), testing::HasSubstr("Removed mount"));
    EXPECT_THAT(result.out(), testing::HasSubstr("on " + qw(mountDirLocal())));
}

TEST_F(FuseTests, EnsureUniqueId)
{
    const std::string dir1 = (mountDirLocalPath() / "dir1").string();
    const std::string dir2 = (mountDirLocalPath() / "dir2").string();
#ifndef WIN32
    fs::create_directory(dir1);
    fs::create_directory(dir2);
#endif

    auto result = executeInClient({"fuse-add", dir1, mountDirCloud(), "--name=name1"});
    ASSERT_TRUE(result.ok());
    EXPECT_THAT(result.out(), testing::HasSubstr("Added a new mount from " + qw(dir1) + " to " + qw(mountDirCloud())));
    EXPECT_THAT(result.out(), testing::HasSubstr("Enabled mount"));

    result = executeInClient({"fuse-add", dir2, mountDirCloud(), "--name=name2"});
    ASSERT_TRUE(result.ok());
    EXPECT_THAT(result.out(), testing::HasSubstr("Added a new mount from " + qw(dir2) + " to " + qw(mountDirCloud())));
    EXPECT_THAT(result.out(), testing::HasSubstr("Enabled mount"));

    result = executeInClient({"fuse-show"});
    ASSERT_TRUE(result.ok());

    auto lines = splitByNewline(result.out());
    ASSERT_EQ(lines.size(), 6); // Column names + 2 mounts + newline + cache size + detail usage

    const std::string firstMountId = megacmd::split(lines[1], " ")[0];
    const std::string secondMountId = megacmd::split(lines[2], " ")[0];
    EXPECT_NE(firstMountId, secondMountId);

    // change names
    result = executeInClient({"fuse-config", "name2",  "--name=name1"});
    ASSERT_FALSE(result.ok()); // not allowed: name clash
    result = executeInClient({"fuse-config", "name2",  "--name=name3"});
    ASSERT_TRUE(result.ok()); // allowed

    {
        result = executeInClient({"fuse-show"});
        ASSERT_TRUE(result.ok());

        auto lines = splitByNewline(result.out());
        ASSERT_EQ(lines.size(), 6); // Column names + 2 mounts + newline + cache size + detail usage

        const std::string secondMountId = megacmd::split(lines[2], " ")[0];
        EXPECT_EQ(secondMountId, "name3");
    }

    removeAllMounts();
}

TEST_F(FuseTests, IntegrityModeFlag)
{
#ifdef WIN32
    // Windows expects mount dir to not exist
    fs::remove_all(mountDirLocal());
#endif
    auto result = executeInClient({"fuse-add", "--disabled", "--integrity=yes", mountDirLocal(), mountDirCloud()});
    ASSERT_FALSE(result.ok());
    EXPECT_THAT(result.err(), testing::HasSubstr("--integrity takes no value in fuse-add"));

    result = executeInClient({"fuse-add", "--disabled", mountDirLocal(), mountDirCloud()});
    ASSERT_TRUE(result.ok());

    result = executeInClient({"fuse-show", mountDirLocal()});
    ASSERT_TRUE(result.ok());
    EXPECT_THAT(result.out(), testing::ContainsRegex("Integrity mode:\\s*NO"));

    result = executeInClient({"fuse-config", "--integrity=yes", mountDirLocal()});
    ASSERT_TRUE(result.ok());
    EXPECT_THAT(result.out(), testing::ContainsRegex("Integrity mode:\\s*YES"));

    result = executeInClient({"fuse-show", mountDirLocal()});
    ASSERT_TRUE(result.ok());
    EXPECT_THAT(result.out(), testing::ContainsRegex("Integrity mode:\\s*YES"));

    result = executeInClient({"fuse-config", "--integrity=maybe", mountDirLocal()});
    ASSERT_FALSE(result.ok());
    EXPECT_THAT(result.err(), testing::HasSubstr("Flag \"integrity\" can only be \"yes\" or \"no\""));

    // Neither the rejected value nor a change to another flag touches the setting.
    result = executeInClient({"fuse-config", "--read-only=yes", mountDirLocal()});
    ASSERT_TRUE(result.ok());
    EXPECT_THAT(result.out(), testing::ContainsRegex("Integrity mode:\\s*YES"));

    result = executeInClient({"fuse-config", "--integrity=no", mountDirLocal()});
    ASSERT_TRUE(result.ok());
    EXPECT_THAT(result.out(), testing::ContainsRegex("Integrity mode:\\s*NO"));

    result = executeInClient({"fuse-remove", mountDirLocal()});
    ASSERT_TRUE(result.ok());

    result = executeInClient({"fuse-add", "--disabled", "--integrity", mountDirLocal(), mountDirCloud()});
    ASSERT_TRUE(result.ok());

    result = executeInClient({"fuse-show", mountDirLocal()});
    ASSERT_TRUE(result.ok());
    EXPECT_THAT(result.out(), testing::ContainsRegex("Integrity mode:\\s*YES"));
}

// A good file reads back the same with or without the check, so this shows the check lets a good
// file through, not that it ran. .txt is not a program extension: only integrity mode checks it.
TEST_F(FuseTests, ReadInIntegrityMode)
{
    const std::string filename = "integrity_mode_file.txt";

    // Spans two chunks, so the check covers more than one chunk MAC.
    std::string content;
    for (int i = 0; content.size() < 300 * 1024; ++i)
    {
        content += "line " + std::to_string(i) + "\n";
    }

    const fs::path source = tmpDirPath() / filename;
    {
        std::ofstream file(source, std::ios::binary);
        file << content;
    }

    executeInClient({"rm", "-f", mountDirCloud() + "/" + filename});
    auto result = executeInClient({"put", source.string(), mountDirCloud() + "/"});
    ASSERT_TRUE(result.ok()) << result.err();

#ifdef WIN32
    // Windows expects mount dir to not exist
    fs::remove_all(mountDirLocal());
#endif
    result = executeInClient({"fuse-add", "--integrity", mountDirLocal(), mountDirCloud()});
    ASSERT_TRUE(result.ok());
    EXPECT_THAT(result.out(), testing::HasSubstr("Enabled mount"));

    // A file uploaded just before the mount was enabled can take a while to show in it.
    const fs::path mountedFile = mountDirLocalPath() / filename;
    const fs::path copiedFile = tmpDirPath() / ("copied_" + filename);
    bool copied = false;
    for (int i = 0; i < 60 && !copied; ++i)
    {
        copied = copyFromMount(mountedFile, copiedFile);
        if (!copied)
        {
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    }
    ASSERT_TRUE(copied) << mountedFile << " could not be read from the mount";

    std::ifstream file(copiedFile, std::ios::binary);
    ASSERT_TRUE(file.is_open());

    const std::string readContent((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    EXPECT_EQ(readContent.size(), content.size());
    EXPECT_TRUE(readContent == content);
}

#endif // WITH_FUSE
