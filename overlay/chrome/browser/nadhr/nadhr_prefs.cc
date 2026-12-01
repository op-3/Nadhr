// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chrome/browser/nadhr/nadhr_prefs.h"

#include <string>

#include "chrome/browser/nadhr/nadhr_pref_names.h"
#include "components/pref_registry/pref_registry_syncable.h"
#include "components/prefs/pref_registry_simple.h"
#include "components/prefs/pref_service.h"
#include "base/strings/string_number_conversions.h"
#include "base/values.h"

namespace nadhr {

void RegisterProfilePrefs(user_prefs::PrefRegistrySyncable* registry) {
  registry->RegisterIntegerPref(prefs::kLayout, static_cast<int>(Layout::kCompact));
  registry->RegisterIntegerPref(prefs::kLayoutApplied, -1);
  registry->RegisterDictionaryPref(prefs::kLayoutOptions);
  registry->RegisterStringPref(prefs::kThemeSelection, "indigo");
  registry->RegisterListPref(prefs::kCustomThemes);
  registry->RegisterBooleanPref(prefs::kNtpShortcutsVisible, true);
  registry->RegisterIntegerPref(prefs::kNtpShortcutsMode,
                                static_cast<int>(ShortcutsMode::kMostVisited));
  registry->RegisterListPref(prefs::kNtpShortcuts);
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

namespace {

const base::Value* LayoutOption(const PrefService& prefs, Layout layout,
                                std::string_view key) {
  const base::DictValue* options =
      prefs.GetDict(prefs::kLayoutOptions)
          .FindDict(base::NumberToString(static_cast<int>(layout)));
  return options ? options->Find(key) : nullptr;
}

}  // namespace

bool GetLayoutBool(const PrefService& prefs, Layout layout, std::string_view key,
                   bool fallback) {
  const base::Value* value = LayoutOption(prefs, layout, key);
  return value && value->is_bool() ? value->GetBool() : fallback;
}

std::string GetLayoutString(const PrefService& prefs, Layout layout,
                            std::string_view key, std::string_view fallback) {
  const base::Value* value = LayoutOption(prefs, layout, key);
  return value && value->is_string() ? value->GetString() : std::string(fallback);
}

}  // namespace nadhr
