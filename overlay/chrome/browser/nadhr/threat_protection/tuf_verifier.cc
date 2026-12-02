// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chrome/browser/nadhr/threat_protection/tuf_verifier.h"

#include <algorithm>
#include <array>
#include <set>
#include <utility>
#include <vector>

#include "base/containers/span.h"
#include "base/json/json_reader.h"
#include "base/memory/ptr_util.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/string_util.h"
#include "crypto/keypair.h"
#include "crypto/sha2.h"
#include "crypto/sign.h"

namespace nadhr::threat_protection {

namespace {

void AppendCanonicalString(std::string_view text, std::string& out) {
  out += '"';
  for (char c : text) {
    if (c == '"' || c == '\\') {
      out += '\\';
    }
    out += c;
  }
  out += '"';
}

bool AppendCanonical(const base::Value& value, std::string& out) {
  switch (value.type()) {
    case base::Value::Type::NONE:
      out += "null";
      return true;
    case base::Value::Type::BOOLEAN:
      out += value.GetBool() ? "true" : "false";
      return true;
    case base::Value::Type::INTEGER:
      out += base::NumberToString(value.GetInt());
      return true;
    case base::Value::Type::DOUBLE:
      return false;  // Canonical JSON has no floats; TUF metadata uses none.
    case base::Value::Type::STRING:
      AppendCanonicalString(value.GetString(), out);
      return true;
    case base::Value::Type::BINARY:
      return false;
    case base::Value::Type::LIST: {
      out += '[';
      bool first = true;
      for (const base::Value& item : value.GetList()) {
        if (!first) {
          out += ',';
        }
        first = false;
        if (!AppendCanonical(item, out)) {
          return false;
        }
      }
      out += ']';
      return true;
    }
    case base::Value::Type::DICT: {
      std::vector<std::pair<std::string_view, const base::Value*>> items;
      for (auto [key, item] : value.GetDict()) {
        items.emplace_back(key, &item);
      }
      // UTF-8 byte order equals code point order, as Python sorts keys.
      std::ranges::sort(items, {}, &std::pair<std::string_view, const base::Value*>::first);
      out += '{';
      bool first = true;
      for (const auto& [key, item] : items) {
        if (!first) {
          out += ',';
        }
        first = false;
        AppendCanonicalString(key, out);
        out += ':';
        if (!AppendCanonical(*item, out)) {
          return false;
        }
      }
      out += '}';
      return true;
    }
  }
  return false;
}

// "2026-12-08T10:00:00Z", the form python-tuf writes.
std::optional<base::Time> ParseExpires(const std::string& text) {
  if (text.size() != 20 || text[4] != '-' || text[7] != '-' || text[10] != 'T' ||
      text[13] != ':' || text[16] != ':' || text[19] != 'Z') {
    return std::nullopt;
  }
  std::array<int, 6> parts = {};
  const std::array<std::pair<size_t, size_t>, 6> fields = {
      {{0, 4}, {5, 2}, {8, 2}, {11, 2}, {14, 2}, {17, 2}}};
  for (size_t i = 0; i < fields.size(); ++i) {
    if (!base::StringToInt(std::string_view(text).substr(fields[i].first, fields[i].second),
                           &parts[i])) {
      return std::nullopt;
    }
  }
  base::Time::Exploded exploded = {};
  exploded.year = parts[0];
  exploded.month = parts[1];
  exploded.day_of_month = parts[2];
  exploded.hour = parts[3];
  exploded.minute = parts[4];
  exploded.second = parts[5];
  base::Time time;
  if (!base::Time::FromUTCExploded(exploded, &time)) {
    return std::nullopt;
  }
  return time;
}

// Verifies one Ed25519 signature from hex strings.
bool VerifyEd25519(const std::string& public_hex,
                   const std::string& signature_hex,
                   std::string_view data) {
  std::array<uint8_t, 32> public_key;
  std::vector<uint8_t> signature;
  if (!base::HexStringToSpan(public_hex, public_key) ||
      !base::HexStringToBytes(signature_hex, &signature) || signature.size() != 64) {
    return false;
  }
  return crypto::sign::Verify(crypto::sign::ED25519,
                              crypto::keypair::PublicKey::FromEd25519PublicKey(public_key),
                              base::as_byte_span(data), signature);
}

int IntOr0(const base::DictValue& dict, std::string_view key) {
  return dict.FindInt(key).value_or(0);
}

}  // namespace

std::optional<std::string> CanonicalJson(const base::Value& value) {
  std::string out;
  if (!AppendCanonical(value, out)) {
    return std::nullopt;
  }
  return out;
}

// static
std::unique_ptr<TufVerifier> TufVerifier::Create(std::string_view trusted_root,
                                                 base::Time now) {
  std::optional<base::DictValue> metadata = base::JSONReader::ReadDict(trusted_root, 0);
  if (!metadata) {
    return nullptr;
  }
  base::DictValue* signed_part = metadata->FindDict("signed");
  const std::string* type = signed_part ? signed_part->FindString("_type") : nullptr;
  if (!type || *type != "root" || !signed_part->FindInt("version")) {
    return nullptr;
  }
  return base::WrapUnique(
      new TufVerifier(std::move(*signed_part), std::string(trusted_root), now));
}

TufVerifier::TufVerifier(base::DictValue root_signed, std::string root_json, base::Time now)
    : root_(std::move(root_signed)), root_json_(std::move(root_json)), now_(now) {}

TufVerifier::~TufVerifier() = default;

int TufVerifier::root_version() const {
  return IntOr0(root_, "version");
}

bool TufVerifier::IsExpired(const base::DictValue& signed_part) const {
  const std::string* expires = signed_part.FindString("expires");
  std::optional<base::Time> time = expires ? ParseExpires(*expires) : std::nullopt;
  return !time || *time <= now_;
}

std::optional<base::DictValue> TufVerifier::Verify(std::string_view data,
                                                   const std::string& role,
                                                   const base::DictValue& root_signed,
                                                   bool check_expiry) const {
  std::optional<base::DictValue> metadata = base::JSONReader::ReadDict(data, 0);
  if (!metadata) {
    return std::nullopt;
  }
  base::DictValue* signed_part = metadata->FindDict("signed");
  const base::ListValue* signatures = metadata->FindList("signatures");
  if (!signed_part || !signatures) {
    return std::nullopt;
  }
  const std::string* type = signed_part->FindString("_type");
  if (!type || *type != role || !signed_part->FindInt("version")) {
    return std::nullopt;
  }
  if (check_expiry && IsExpired(*signed_part)) {
    return std::nullopt;
  }
  std::optional<std::string> canonical = CanonicalJson(base::Value(signed_part->Clone()));
  if (!canonical) {
    return std::nullopt;
  }

  const base::DictValue* roles = root_signed.FindDict("roles");
  const base::DictValue* role_info = roles ? roles->FindDict(role) : nullptr;
  const base::DictValue* keys = root_signed.FindDict("keys");
  const base::ListValue* keyids = role_info ? role_info->FindList("keyids") : nullptr;
  const int threshold = role_info ? role_info->FindInt("threshold").value_or(0) : 0;
  if (!keys || !keyids || threshold < 1) {
    return std::nullopt;
  }
  std::set<std::string> authorized;
  for (const base::Value& id : *keyids) {
    if (id.is_string()) {
      authorized.insert(id.GetString());
    }
  }
  std::set<std::string> valid;  // Each key counts once.
  for (const base::Value& signature : *signatures) {
    const base::DictValue* sig = signature.GetIfDict();
    const std::string* keyid = sig ? sig->FindString("keyid") : nullptr;
    const std::string* value = sig ? sig->FindString("sig") : nullptr;
    if (!keyid || !value || !authorized.contains(*keyid) || valid.contains(*keyid)) {
      continue;
    }
    const base::DictValue* key = keys->FindDict(*keyid);
    const std::string* keytype = key ? key->FindString("keytype") : nullptr;
    const std::string* scheme = key ? key->FindString("scheme") : nullptr;
    const base::DictValue* keyval = key ? key->FindDict("keyval") : nullptr;
    const std::string* public_hex = keyval ? keyval->FindString("public") : nullptr;
    if (!keytype || *keytype != "ed25519" || !scheme || *scheme != "ed25519" || !public_hex) {
      continue;
    }
    if (VerifyEd25519(*public_hex, *value, *canonical)) {
      valid.insert(*keyid);
    }
  }
  if (static_cast<int>(valid.size()) < threshold) {
    return std::nullopt;
  }
  return std::move(*signed_part);
}

bool TufVerifier::UpdateRoot(std::string_view next) {
  // Signed by the current root's root keys and by the new root's own.
  std::optional<base::DictValue> by_old = Verify(next, "root", root_, /*check_expiry=*/false);
  if (!by_old || IntOr0(*by_old, "version") != root_version() + 1) {
    return false;
  }
  std::optional<base::DictValue> by_new = Verify(next, "root", *by_old, false);
  if (!by_new) {
    return false;
  }
  root_ = std::move(*by_new);
  root_json_ = std::string(next);
  return true;
}

bool TufVerifier::RootIsCurrent() const {
  return !IsExpired(root_);
}

bool TufVerifier::UpdateTimestamp(std::string_view data,
                                  int trusted_timestamp_version,
                                  int trusted_snapshot_version) {
  std::optional<base::DictValue> ts = Verify(data, "timestamp", root_, true);
  if (!ts || IntOr0(*ts, "version") < trusted_timestamp_version) {
    return false;
  }
  const base::DictValue* meta = ts->FindDict("meta");
  const base::DictValue* snapshot = meta ? meta->FindDict("snapshot.json") : nullptr;
  const int snapshot_version = snapshot ? IntOr0(*snapshot, "version") : 0;
  if (snapshot_version < 1 || snapshot_version < trusted_snapshot_version) {
    return false;
  }
  timestamp_version_ = IntOr0(*ts, "version");
  snapshot_version_ = snapshot_version;
  return true;
}

bool TufVerifier::UpdateSnapshot(std::string_view data, int trusted_targets_version) {
  std::optional<base::DictValue> snapshot = Verify(data, "snapshot", root_, true);
  if (!snapshot || snapshot_version_ < 1 ||
      IntOr0(*snapshot, "version") != snapshot_version_) {
    return false;
  }
  const base::DictValue* meta = snapshot->FindDict("meta");
  const base::DictValue* targets = meta ? meta->FindDict("targets.json") : nullptr;
  const int targets_version = targets ? IntOr0(*targets, "version") : 0;
  if (targets_version < 1 || targets_version < trusted_targets_version) {
    return false;
  }
  targets_version_ = targets_version;
  return true;
}

bool TufVerifier::UpdateTargets(std::string_view data) {
  std::optional<base::DictValue> targets = Verify(data, "targets", root_, true);
  if (!targets || targets_version_ < 1 ||
      IntOr0(*targets, "version") != targets_version_ || !targets->FindDict("targets")) {
    return false;
  }
  targets_ = std::move(*targets);
  return true;
}

std::optional<TufVerifier::TargetInfo> TufVerifier::GetTarget(std::string_view name) const {
  const base::DictValue* all = targets_ ? targets_->FindDict("targets") : nullptr;
  const base::DictValue* target = all ? all->FindDict(name) : nullptr;
  const base::DictValue* hashes = target ? target->FindDict("hashes") : nullptr;
  const std::string* sha256 = hashes ? hashes->FindString("sha256") : nullptr;
  const std::optional<int> length = target ? target->FindInt("length") : std::nullopt;
  if (!sha256 || sha256->size() != 64 || !length || *length < 0) {
    return std::nullopt;
  }
  return TargetInfo{*length, base::ToLowerASCII(*sha256)};
}

// static
bool TufVerifier::TargetMatches(const TargetInfo& info, std::string_view data) {
  return static_cast<int64_t>(data.size()) == info.length &&
         base::ToLowerASCII(base::HexEncode(crypto::SHA256Hash(base::as_byte_span(data)))) ==
             info.sha256_hex;
}

}  // namespace nadhr::threat_protection
