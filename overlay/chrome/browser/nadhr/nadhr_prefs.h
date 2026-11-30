// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CHROME_BROWSER_NADHR_NADHR_PREFS_H_
#define CHROME_BROWSER_NADHR_NADHR_PREFS_H_

class PrefRegistrySimple;

namespace user_prefs {
class PrefRegistrySyncable;
}

namespace nadhr {

// Registers every Nadhr profile pref. Called from RegisterProfilePrefs() in
// chrome/browser/prefs/browser_prefs.cc.
void RegisterProfilePrefs(user_prefs::PrefRegistrySyncable* registry);

// Registers every Nadhr local state pref. Called from RegisterLocalState().
void RegisterLocalStatePrefs(PrefRegistrySimple* registry);

}  // namespace nadhr

#endif  // CHROME_BROWSER_NADHR_NADHR_PREFS_H_
