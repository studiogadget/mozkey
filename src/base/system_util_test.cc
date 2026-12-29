// Copyright 2010-2021, Google Inc.
// All rights reserved.
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are
// met:
//
//     * Redistributions of source code must retain the above copyright
// notice, this list of conditions and the following disclaimer.
//     * Redistributions in binary form must reproduce the above
// copyright notice, this list of conditions and the following disclaimer
// in the documentation and/or other materials provided with the
// distribution.
//     * Neither the name of Google Inc. nor the names of its
// contributors may be used to endorse or promote products derived from
// this software without specific prior written permission.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
// "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
// LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
// A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
// OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
// LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
// DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
// THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
// (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
// OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

#include "base/system_util.h"

#include <string>

#include "base/environ_mock.h"
#include "base/file_util.h"
#include "base/file_util_mock.h"
#include "testing/gmock.h"
#include "testing/gunit.h"

#ifdef _WIN32
#include "base/windows_profile_internal.h"
#endif

namespace mozc {

#ifdef _WIN32
TEST(WindowsProfileTest, FailedLookupNeverProducesProductPath) {
  using windows_profile_internal::LookupLocalAppData;
  using windows_profile_internal::ProfileDirectory;
  FileUtilMock files;
  EXPECT_TRUE(LookupLocalAppData([](std::string*) { return -1L; }).empty());
  const std::string failed = LookupLocalAppData([](std::string* path) {
    *path = R"(C:\Synthetic\LocalLow)";
    return -1L;
  });
  EXPECT_TRUE(failed.empty());
  EXPECT_TRUE(ProfileDirectory(failed).empty());
  for (const char* invalid : {"", "Mozc", "C:relative", R"(\root)", "/root",
                              R"(\\server)", R"(\\.\pipe\name)", R"(C:\)",
                              R"(C:\dir\..\other)", R"(\\?\C:relative)"}) {
    const std::string root = LookupLocalAppData([invalid](std::string* path) {
      *path = invalid;
      return 0L;
    });
    EXPECT_TRUE(root.empty());
    EXPECT_TRUE(ProfileDirectory(root).empty());
  }
  EXPECT_FALSE(FileUtil::DirectoryExists("Mozc").ok());
}

TEST(WindowsProfileTest, AbsolutePathsAndAppContainer) {
  for (const char* valid : {R"(C:\Synthetic\LocalLow)", "d:/LocalLow",
                            R"(\\server\share)", R"(\\?\C:\LocalLow)",
                            R"(\\?\UNC\server\share\LocalLow)"}) {
    EXPECT_EQ(windows_profile_internal::LookupLocalAppData(
                  [valid](std::string* path) {
                    *path = valid;
                    return 0L;
                  }),
              valid);
  }
  using windows_profile_internal::ConvertAppContainerPath;
  std::string path = R"(C:\Synthetic\Local)";
  EXPECT_FALSE(ConvertAppContainerPath(path));
  path = R"(relative\Packages\id)";
  EXPECT_FALSE(ConvertAppContainerPath(path));
  path = R"(C:\Synthetic\Local\Packages\id)";
  EXPECT_TRUE(ConvertAppContainerPath(path));
  EXPECT_EQ(path, R"(C:\Synthetic\LocalLow)");
#ifndef GOOGLE_JAPANESE_INPUT_BUILD
  EXPECT_EQ(windows_profile_internal::ProfileDirectory(path),
            R"(C:\Synthetic\LocalLow\Mozc)");
#endif
}
#endif  // _WIN32

class SystemUtilTest : public testing::Test {};

TEST_F(SystemUtilTest, GetUserProfileDirectory) {
#if defined(OS_CHROMEOS)
  EXPECT_EQ(SystemUtil::GetUserProfileDirectory(), "/mutable");

#elif defined(__wasm__)
  EXPECT_EQ(SystemUtil::GetUserProfileDirectory(), "/tmp");

#elif defined(__ANDROID__)
  EXPECT_TRUE(SystemUtil::GetUserProfileDirectory().empty());

#elif defined(_WIN32)
  FileUtilMock files;
  SystemUtil::SetUserProfileDirectory("C:relative");
  EXPECT_TRUE(SystemUtil::GetUserProfileDirectory().empty());
  EXPECT_TRUE(SystemUtil::GetLoggingDirectory().empty());
  EXPECT_TRUE(SystemUtil::GetUserProfilePath("test.db").empty());
  EXPECT_FALSE(FileUtil::DirectoryExists("Mozc").ok());
  SystemUtil::SetUserProfileDirectory(R"(C:\Synthetic\Profile)");
  EXPECT_EQ(SystemUtil::GetUserProfileDirectory(), R"(C:\Synthetic\Profile)");
  EXPECT_EQ(SystemUtil::GetLoggingDirectory(), R"(C:\Synthetic\Profile)");
  SystemUtil::SetUserProfileDirectory("");
#elif defined(__APPLE__)
  // TODO(komatsu): write a test.

#elif defined(__linux__)
  EnvironMock environ_mock;
  FileUtilMock file_util_mock;
  SystemUtil::SetUserProfileDirectory("");

  // The default path is "$HOME/.config/mozkey".
  EXPECT_FALSE(FileUtil::DirectoryExists("/home/mozcuser/.config/mozkey").ok());
  EXPECT_EQ("/home/mozcuser/.config/mozkey",
            SystemUtil::GetUserProfileDirectory());
  EXPECT_OK(FileUtil::DirectoryExists("/home/mozcuser/.config/mozkey"));

  environ_mock.SetEnv("XDG_CONFIG_HOME", "/tmp/config");

  // Once the dir is initialized, the value is not changed.
  EXPECT_EQ("/home/mozcuser/.config/mozkey",
            SystemUtil::GetUserProfileDirectory());

  // Resets the cache by setting an empty string.
  SystemUtil::SetUserProfileDirectory("");

  // $XDG_CONFIG_HOME is already set to "/tmp/config" above.
  EXPECT_FALSE(FileUtil::DirectoryExists("/tmp/config/mozkey").ok());
  EXPECT_EQ("/tmp/config/mozkey", SystemUtil::GetUserProfileDirectory());
  EXPECT_OK(FileUtil::DirectoryExists("/tmp/config/mozkey"));

  // Resets again.
  SystemUtil::SetUserProfileDirectory("");

  // A pre-existing Mozc legacy directory must not redirect Mozkey's profile.
  EXPECT_OK(FileUtil::CreateDirectory("/home/mozcuser/.mozc"));
  EXPECT_OK(FileUtil::DirectoryExists("/home/mozcuser/.mozc"));
  environ_mock.SetEnv("XDG_CONFIG_HOME", "");
  EXPECT_EQ("/home/mozcuser/.config/mozkey",
            SystemUtil::GetUserProfileDirectory());
  EXPECT_OK(FileUtil::DirectoryExists("/home/mozcuser/.config/mozkey"));

  // Resets again to avoid side effects to other tests.
  SystemUtil::SetUserProfileDirectory("");

#else  // Platforms
#error Undefined target platform.

#endif  // Platforms
}

#if defined(__linux__) && !defined(__ANDROID__)
TEST_F(SystemUtilTest, LinuxInstallationPathsAreMozkeySpecific) {
  EXPECT_EQ(SystemUtil::GetServerDirectory(), "/usr/lib/mozkey");
  EXPECT_EQ(SystemUtil::GetServerPath(), "/usr/lib/mozkey/mozc_server");
  EXPECT_EQ(SystemUtil::GetRendererPath(), "/usr/lib/mozkey/mozc_renderer");
  EXPECT_EQ(SystemUtil::GetToolPath(), "/usr/lib/mozkey/mozc_tool");
  EXPECT_EQ(SystemUtil::GetDocumentDirectory(), "/usr/lib/mozkey/documents");
}
#endif  // __linux__ && !__ANDROID__

TEST_F(SystemUtilTest, GetTotalPhysicalMemoryTest) {
  EXPECT_GT(SystemUtil::GetTotalPhysicalMemory(), 0);
}

#ifdef __ANDROID__
TEST_F(SystemUtilTest, GetOSVersionStringTestForAndroid) {
  std::string result = SystemUtil::GetOSVersionString();
  // |result| must start with "Android ".
  EXPECT_TRUE(result.starts_with("Android "));
}
#endif  // __ANDROID__

}  // namespace mozc
