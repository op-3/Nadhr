// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CHROME_BROWSER_NADHR_NADHR_PREFS_H_
#define CHROME_BROWSER_NADHR_NADHR_PREFS_H_

#include <string>
#include <string_view>

#include "chrome/browser/nadhr/nadhr_pref_names.h"

class PrefRegistrySimple;
class PrefService;

namespace user_prefs {
class PrefRegistrySyncable;
}

namespace nadhr {

// Registers every Nadhr profile pref. Called from RegisterProfilePrefs() in
// chrome/browser/prefs/browser_prefs.cc.
void RegisterProfilePrefs(user_prefs::PrefRegistrySyncable* registry);

// Registers every Nadhr local state pref. Called from RegisterLocalState().
void RegisterLocalStatePrefs(PrefRegistrySimple* registry);

// Per-layout options (prefs::kLayoutOptions). Keys and values:
//   "density"      "compact" | "comfortable"      Classic, Dynamic, Compact
//   "bookmarks"    "always" | "ntp" | "hidden"    Classic, Dynamic, Compact
//   "home"         bool                           Classic, Dynamic, Compact
//   "forward"      bool                           Classic, Dynamic, Compact
//   "width"        "narrow" | "normal" | "wide"   Vertical
//   "auto_collapse" bool                          Vertical
//   "auto_hide"    bool                           Focus (false: toolbar stays)
//   "reveal_on_hover" bool                        Focus
// A missing or malformed value gives `fallback`.
bool GetLayoutBool(const PrefService& prefs, Layout layout, std::string_view key,
                   bool fallback);
std::string GetLayoutString(const PrefService& prefs, Layout layout,
                            std::string_view key, std::string_view fallback);

}  // namespace nadhr

#endif  // CHROME_BROWSER_NADHR_NADHR_PREFS_H_
