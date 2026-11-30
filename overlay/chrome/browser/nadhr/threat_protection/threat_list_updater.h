// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CHROME_BROWSER_NADHR_THREAT_PROTECTION_THREAT_LIST_UPDATER_H_
#define CHROME_BROWSER_NADHR_THREAT_PROTECTION_THREAT_LIST_UPDATER_H_

namespace nadhr::threat_protection {

// Starts the periodic signed update of the threat lists, once per browser
// session (idempotent). Updates run only when policy sets both the mirror URL
// and its trusted root (prefs kThreatProtectionUpdateUrl / TrustedRoot):
// there is no Nadhr-run update server. Each update verifies TUF metadata with
// TufVerifier, downloads only the lists named by the signed index, checks
// their length, SHA-256 and format, then installs them atomically and reloads
// ThreatListStore. Any failure keeps the installed lists (offline-safe).
void StartThreatListUpdates();

}  // namespace nadhr::threat_protection

#endif  // CHROME_BROWSER_NADHR_THREAT_PROTECTION_THREAT_LIST_UPDATER_H_
