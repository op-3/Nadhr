// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CHROME_BROWSER_NADHR_THREAT_PROTECTION_HOST_LIST_H_
#define CHROME_BROWSER_NADHR_THREAT_PROTECTION_HOST_LIST_H_

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace nadhr::threat_protection {

// One decoded threat list in Nadhr's NTPL format. This is the C++ port of
// threat_intel/listformat.py, the reference implementation; both must give
// identical results (threat_intel/tests/test_listformat.py holds the vectors).
//
//   offset  size  field
//   0       4     magic "NTPL"
//   4       2     format version (1), big-endian
//   6       2     reserved, zero
//   8       4     entry count N, big-endian
//   12      8*N   sorted unique uint64: first 8 bytes of SHA-256(host), big-endian
class HostList {
 public:
  // Returns nullopt for anything that is not a valid list.
  static std::optional<HostList> Parse(std::span<const uint8_t> data);

  HostList(HostList&&);
  HostList& operator=(HostList&&);
  ~HostList();

  // `host` as GURL::HostNoBrackets() gives it (lowercase, punycode). Returns
  // the listed host or parent domain that matches, or nullopt. A host matches
  // if it or a parent domain with at least two labels is listed; a listed IP
  // matches only that exact IP.
  std::optional<std::string> Match(std::string_view host) const;

  size_t size() const { return hashes_.size(); }

  static uint64_t HostHash(std::string_view canonical_host);

 private:
  explicit HostList(std::vector<uint64_t> hashes);
  bool Contains(uint64_t hash) const;

  std::vector<uint64_t> hashes_;
};

}  // namespace nadhr::threat_protection

#endif  // CHROME_BROWSER_NADHR_THREAT_PROTECTION_HOST_LIST_H_
