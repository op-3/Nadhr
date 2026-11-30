// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CHROME_BROWSER_NADHR_THREAT_PROTECTION_TUF_VERIFIER_H_
#define CHROME_BROWSER_NADHR_THREAT_PROTECTION_TUF_VERIFIER_H_

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "base/time/time.h"
#include "base/values.h"

namespace nadhr::threat_protection {

// OLPC canonical JSON (as used by TUF and securesystemslib): sorted keys, no
// whitespace, only '"' and '\' escaped, integers only. nullopt if `value`
// holds a non-integral number (TUF metadata never does).
std::optional<std::string> CanonicalJson(const base::Value& value);

// A minimal client-side verifier for The Update Framework, for exactly the
// repositories threat_intel/repository.py publishes: Ed25519 keys, one or
// more keys per role with a threshold, consistent snapshots, no delegations,
// SHA-256 target hashes. It follows the TUF client workflow:
//
//   root rotation (N+1.root.json signed by the old and the new root keys),
//   then timestamp, snapshot and targets, each signed by its role's keys,
//   never older than what was trusted before (rollback), never expired
//   (freeze), and versions chained timestamp -> snapshot -> targets
//   (mix-and-match). Targets are checked by length and SHA-256.
//
// Pure: no I/O. Feed it bytes in order; any false return means "do not
// trust anything new" and the caller keeps the installed lists.
class TufVerifier {
 public:
  struct TargetInfo {
    int64_t length = 0;
    std::string sha256_hex;
  };

  // `trusted_root`: the newest root.json already trusted (the bundled or
  // policy-provided root, or a later one persisted after rotation). It is
  // trusted by definition, so its own signatures are not checked again.
  static std::unique_ptr<TufVerifier> Create(std::string_view trusted_root, base::Time now);

  ~TufVerifier();

  int root_version() const;
  // The newest verified root, to persist for the next update.
  const std::string& root_json() const { return root_json_; }

  // Root rotation: `next` must be version root_version() + 1.
  bool UpdateRoot(std::string_view next);
  // After rotation: the final root must not be expired.
  bool RootIsCurrent() const;

  // `trusted_*`: versions from the previous successful update (0 if none).
  bool UpdateTimestamp(std::string_view data, int trusted_timestamp_version,
                       int trusted_snapshot_version);
  int snapshot_version() const { return snapshot_version_; }
  int timestamp_version() const { return timestamp_version_; }

  bool UpdateSnapshot(std::string_view data, int trusted_targets_version);
  int targets_version() const { return targets_version_; }

  bool UpdateTargets(std::string_view data);
  std::optional<TargetInfo> GetTarget(std::string_view name) const;

  static bool TargetMatches(const TargetInfo& info, std::string_view data);

 private:
  TufVerifier(base::DictValue root_signed, std::string root_json, base::Time now);

  // Parses `data` as TUF metadata of `role`, checks its type, expiry and
  // signatures (threshold of `role`'s keys in `root_signed`), and returns its
  // "signed" part.
  std::optional<base::DictValue> Verify(std::string_view data,
                                        const std::string& role,
                                        const base::DictValue& root_signed,
                                        bool check_expiry) const;
  bool IsExpired(const base::DictValue& signed_part) const;

  base::DictValue root_;  // "signed" of the trusted root.
  std::string root_json_;
  const base::Time now_;
  int timestamp_version_ = 0;
  int snapshot_version_ = 0;  // From timestamp: the snapshot to fetch.
  int targets_version_ = 0;   // From snapshot: the targets to fetch.
  std::optional<base::DictValue> targets_;
};

}  // namespace nadhr::threat_protection

#endif  // CHROME_BROWSER_NADHR_THREAT_PROTECTION_TUF_VERIFIER_H_
