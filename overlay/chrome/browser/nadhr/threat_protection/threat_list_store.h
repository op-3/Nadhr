// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CHROME_BROWSER_NADHR_THREAT_PROTECTION_THREAT_LIST_STORE_H_
#define CHROME_BROWSER_NADHR_THREAT_PROTECTION_THREAT_LIST_STORE_H_

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "base/files/file_path.h"
#include "base/functional/callback.h"
#include "base/memory/weak_ptr.h"
#include "base/no_destructor.h"
#include "chrome/browser/nadhr/threat_protection/host_list.h"

namespace nadhr::threat_protection {

// A host found on a threat list.
struct ThreatMatch {
  std::string list;         // List file name, e.g. "cert-polska.ntpl".
  std::string host;         // The listed host or parent domain that matched.
  std::string attribution;  // Licence attribution to show, possibly empty.
};

// The lists installed in <user data>/Nadhr Threat Protection, in the layout
// written by the signed-update client (threat_intel/client.py and the
// browser's updater): state.json names the verified list directory, its
// lists and their attributions. Loaded once on a background thread; lookups
// are in memory and synchronous. Browser-wide, UI thread only.
class ThreatListStore {
 public:
  struct Entry {
    std::string name;
    HostList list;
    std::string attribution;
  };

  static ThreatListStore* Get();
  // The directory signed updates install lists in.
  static base::FilePath InstallDir();
  // Lists shipped with Nadhr (next to chrome.dll), used until an update has
  // installed lists: protection works from the first launch, offline.
  static base::FilePath BundledDir();
  // Reads an installed set (blocking; tests and the background loader).
  static std::vector<Entry> ReadInstalled(const base::FilePath& dir);

  ThreatListStore(const ThreatListStore&) = delete;
  ThreatListStore& operator=(const ThreatListStore&) = delete;

  // Starts loading the installed lists if that has not happened yet.
  void EnsureLoaded();
  // Loads the installed lists again (after an update installed new ones).
  void Reload();

  bool loaded() const { return loaded_; }
  // Runs `callback` once the lists have been loaded (immediately if they are).
  void RunWhenLoaded(base::OnceClosure callback);
  std::optional<ThreatMatch> Match(std::string_view host) const;

 private:
  friend class base::NoDestructor<ThreatListStore>;
  ThreatListStore();
  ~ThreatListStore();

  void OnLoaded(std::vector<Entry> lists);

  std::vector<Entry> lists_;
  bool loaded_ = false;
  bool loading_ = false;
  std::vector<base::OnceClosure> on_loaded_;
  base::WeakPtrFactory<ThreatListStore> weak_factory_{this};
};

}  // namespace nadhr::threat_protection

#endif  // CHROME_BROWSER_NADHR_THREAT_PROTECTION_THREAT_LIST_STORE_H_
