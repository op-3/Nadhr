// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chrome/browser/nadhr/nadhr_prefs.h"

#include <string>

#include "chrome/browser/nadhr/nadhr_pref_names.h"
#include "components/pref_registry/pref_registry_syncable.h"
#include "components/prefs/pref_registry_simple.h"

namespace nadhr {

void RegisterProfilePrefs(user_prefs::PrefRegistrySyncable* registry) {
  registry->RegisterIntegerPref(prefs::kLayout, static_cast<int>(Layout::kCompact));
  registry->RegisterIntegerPref(prefs::kLayoutApplied, -1);
  registry->RegisterBooleanPref(prefs::kOnboardingCompleted, false);
  registry->RegisterIntegerPref(prefs::kOnboardingLastStep, 0);
  registry->RegisterBooleanPref(prefs::kThreatProtectionEnabled, true);
  registry->RegisterListPref(prefs::kThreatProtectionAllowlist);
  registry->RegisterBooleanPref(prefs::kThreatProtectionProceedAllowed, true);
}

void RegisterLocalStatePrefs(PrefRegistrySimple* registry) {
  registry->RegisterIntegerPref(prefs::kPerformanceMode,
                                static_cast<int>(PerformanceMode::kAdaptive));
  registry->RegisterIntegerPref(prefs::kPerformanceModeApplied, -1);
  registry->RegisterStringPref(prefs::kThreatProtectionUpdateUrl, std::string());
  registry->RegisterStringPref(prefs::kThreatProtectionTrustedRoot, std::string());
}

}  // namespace nadhr
