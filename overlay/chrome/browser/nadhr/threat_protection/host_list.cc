// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chrome/browser/nadhr/threat_protection/host_list.h"

#include <algorithm>
#include <utility>

#include "base/containers/span.h"
#include "base/numerics/byte_conversions.h"
#include "base/strings/string_split.h"
#include "crypto/sha2.h"
#include "net/base/ip_address.h"

namespace nadhr::threat_protection {

namespace {

constexpr size_t kHeaderSize = 12;
constexpr size_t kMaxHostLength = 253;
constexpr size_t kMaxLabelLength = 63;

bool IsIPLiteral(std::string_view text) {
  net::IPAddress address;
  return address.AssignFromIPLiteral(text);
}

bool IsValidLabel(std::string_view label) {
  if (label.empty() || label.size() > kMaxLabelLength) {
    return false;
  }
  return std::ranges::all_of(label, [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
  });
}

}  // namespace

HostList::HostList(std::vector<uint64_t> hashes) : hashes_(std::move(hashes)) {}
HostList::HostList(HostList&&) = default;
HostList& HostList::operator=(HostList&&) = default;
HostList::~HostList() = default;

// static
std::optional<HostList> HostList::Parse(std::span<const uint8_t> data) {
  if (data.size() < kHeaderSize || data[0] != 'N' || data[1] != 'T' || data[2] != 'P' ||
      data[3] != 'L') {
    return std::nullopt;
  }
  const uint16_t version = base::U16FromBigEndian(data.subspan<4, 2>());
  const uint16_t reserved = base::U16FromBigEndian(data.subspan<6, 2>());
  const uint64_t count = base::U32FromBigEndian(data.subspan<8, 4>());
  if (version != 1 || reserved != 0 || data.size() - kHeaderSize != count * 8) {
    return std::nullopt;
  }
  std::vector<uint64_t> hashes;
  hashes.reserve(count);
  for (size_t offset = kHeaderSize; offset < data.size(); offset += 8) {
    const uint64_t value = base::U64FromBigEndian(data.subspan(offset).first<8>());
    if (!hashes.empty() && value <= hashes.back()) {
      return std::nullopt;  // Must be sorted and unique.
    }
    hashes.push_back(value);
  }
  return HostList(std::move(hashes));
}

// static
uint64_t HostList::HostHash(std::string_view canonical_host) {
  const auto digest = crypto::SHA256Hash(base::as_byte_span(canonical_host));
  return base::U64FromBigEndian(std::span(digest).first<8>());
}

bool HostList::Contains(uint64_t hash) const {
  return std::ranges::binary_search(hashes_, hash);
}

std::optional<std::string> HostList::Match(std::string_view host) const {
  if (!host.empty() && host.back() == '.') {
    host.remove_suffix(1);
  }
  if (host.empty() || host.size() > kMaxHostLength) {
    return std::nullopt;
  }
  if (IsIPLiteral(host)) {
    if (Contains(HostHash(host))) {
      return std::string(host);
    }
    return std::nullopt;
  }
  const std::vector<std::string_view> labels =
      base::SplitStringPiece(host, ".", base::KEEP_WHITESPACE, base::SPLIT_WANT_ALL);
  if (labels.size() < 2 || !std::ranges::all_of(labels, IsValidLabel)) {
    return std::nullopt;
  }
  // The host itself, then each parent with at least two labels. A listed IP
  // matches only that exact IP, never a hostname ending in it.
  size_t offset = 0;
  for (size_t i = 0; i + 1 < labels.size(); ++i) {
    const std::string_view candidate = host.substr(offset);
    if (!IsIPLiteral(candidate) && Contains(HostHash(candidate))) {
      return std::string(candidate);
    }
    offset += labels[i].size() + 1;
  }
  return std::nullopt;
}

}  // namespace nadhr::threat_protection
