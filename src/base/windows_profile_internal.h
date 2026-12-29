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

#ifndef MOZC_BASE_WINDOWS_PROFILE_INTERNAL_H_
#define MOZC_BASE_WINDOWS_PROFILE_INTERNAL_H_

#include <string>
#include <string_view>

namespace mozc::windows_profile_internal {

// Takes only a validated lookup result (empty on failure).
std::string ProfileDirectory(std::string dir);

// Check syntax without resolving anything against the host's current directory.
// Accept drive and UNC paths, including their extended-length forms.
inline bool IsProfilePath(std::string_view path) {
  constexpr std::string_view separators = R"(\/)";
  const bool extended = path.starts_with(R"(\\?\)");
  if (extended) {
    path.remove_prefix(4);
    if (path.find('/') != std::string_view::npos) {
      return false;
    }
  }
  int required = 2;
  if (path.size() >= 3 && path[1] == ':' &&
      separators.find(path[2]) != std::string_view::npos &&
      ((path[0] >= 'A' && path[0] <= 'Z') ||
       (path[0] >= 'a' && path[0] <= 'z'))) {
    required = 1;
    path.remove_prefix(3);
  } else if (extended && (path.starts_with(R"(UNC\)") ||
                          path.starts_with(R"(unc\)"))) {
    path.remove_prefix(4);
  } else if (!extended && (path.starts_with(R"(\\)") ||
                           path.starts_with("//"))) {
    path.remove_prefix(2);
  } else {
    return false;
  }

  // Require at least a directory on a drive, or a server and share for UNC.
  int components = 0;
  while (!path.empty()) {
    const auto end = path.find_first_of(separators);
    const auto part = path.substr(0, end);
    if (part.empty() || part.back() == '.' || part.back() == ' ' ||
        part.find_first_of(R"(:*?"<>|)") != std::string_view::npos) {
      return false;
    }
    for (unsigned char c : part) {
      if (c < 32) {
        return false;
      }
    }
    ++components;
    if (end == std::string_view::npos) {
      break;
    }
    path.remove_prefix(end + 1);
  }
  return components >= required;
}

// Never retain a partial result after a failed HRESULT or structured exception.
template <typename Lookup>
std::string LookupLocalAppData(Lookup lookup) {
  std::string path;
  if (lookup(&path) != 0 || !IsProfilePath(path)) {
    return {};
  }
  return path;
}

inline bool ConvertAppContainerPath(std::string& path) {
  constexpr std::string_view marker = R"(\Packages\)";
  const auto pos = path.rfind(marker);
  if (pos == std::string::npos || pos + marker.size() >= path.size() ||
      !IsProfilePath(path)) {
    return false;
  }
  path.erase(pos);
  path += "Low";
  return IsProfilePath(path);
}

}  // namespace mozc::windows_profile_internal

#endif  // MOZC_BASE_WINDOWS_PROFILE_INTERNAL_H_
