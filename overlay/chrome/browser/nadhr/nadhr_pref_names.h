// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CHROME_BROWSER_NADHR_NADHR_PREF_NAMES_H_
#define CHROME_BROWSER_NADHR_NADHR_PREF_NAMES_H_

namespace nadhr::prefs {

// Profile prefs.

// Browser layout preset, a `nadhr::Layout`. Changing it rewrites the
// Chromium prefs each layout is made of (see nadhr_layout_controller.cc).
inline constexpr char kLayout[] = "nadhr.layout";

// The layout whose Chromium prefs were last written (-1: none yet), so a new
// profile gets its default layout once, without rewriting the user's own
// adjustments on every launch.
inline constexpr char kLayoutApplied[] = "nadhr.layout_applied";

// Per-layout customization, a dictionary keyed by the layout value ("0".."4")
// whose values are dictionaries of that layout's options (see
// nadhr_prefs.h, LayoutOption*). A missing key means the layout default, so
// "Reset layout" removes one entry and leaves the other layouts alone.
inline constexpr char kLayoutOptions[] = "nadhr.layout_options";

// Customize Nadhr > Appearance: the selected theme, a preset id (e.g.
// "indigo") or "custom:<id>" for a saved custom theme. The colors themselves
// are Chromium's (ThemeService user color + variant); this only records which
// card is selected.
inline constexpr char kThemeSelection[] = "nadhr.theme.selection";

// Saved custom themes: a list of {id, name, primary, secondary, variant}
// (colors "#rrggbb"). Local to the profile, never synced.
inline constexpr char kCustomThemes[] = "nadhr.theme.custom";

// New Tab page shortcuts: shown or not, which kind (a `nadhr::ShortcutsMode`)
// and the user's own list of {url, title}.
inline constexpr char kNtpShortcutsVisible[] = "nadhr.ntp.shortcuts_visible";
inline constexpr char kNtpShortcutsMode[] = "nadhr.ntp.shortcuts_mode";
inline constexpr char kNtpShortcuts[] = "nadhr.ntp.shortcuts";

// Whether the first-run onboarding (chrome://nadhr-welcome) was finished or
// skipped in this profile.
inline constexpr char kOnboardingCompleted[] = "nadhr.onboarding.completed";

// Last onboarding step shown, so an interrupted onboarding resumes there.
inline constexpr char kOnboardingLastStep[] = "nadhr.onboarding.last_step";

// Whether navigations to sites on Nadhr's threat lists show a warning page.
// Mapped from the NadhrThreatProtectionEnabled policy.
inline constexpr char kThreatProtectionEnabled[] = "nadhr.threat_protection.enabled";

// Domains never blocked by threat protection (subdomains included). Mapped
// from the NadhrThreatProtectionAllowlistDomains policy.
inline constexpr char kThreatProtectionAllowlist[] = "nadhr.threat_protection.allowlist";

// Whether the warning page offers "continue anyway". Mapped from the
// NadhrThreatProtectionProceedAnywayDisabled policy (inverted).
inline constexpr char kThreatProtectionProceedAllowed[] =
    "nadhr.threat_protection.proceed_allowed";

// Local state prefs.

// Adaptive Resource Engine mode, a `nadhr::PerformanceMode`.
inline constexpr char kPerformanceMode[] = "nadhr.performance_mode";

// The mode whose settings were last written (-1: none yet). Lets the default
// mode apply on first run, without rewriting user changes on later launches.
inline constexpr char kPerformanceModeApplied[] = "nadhr.performance_mode_applied";

// Signed threat-list updates (threat_intel/repository.py layout): the mirror's
// base URL (http(s) or file) and the trusted root.json of that repository.
// Both are set by policy; with either empty, no updates are fetched.
inline constexpr char kThreatProtectionUpdateUrl[] = "nadhr.threat_protection.update_url";
inline constexpr char kThreatProtectionTrustedRoot[] =
    "nadhr.threat_protection.trusted_root";

}  // namespace nadhr::prefs

namespace nadhr {

// Values of prefs::kLayout. Persisted: never renumber. kVertical was called
// Modern before Dynamic and Compact existed; the stored value is unchanged.
enum class Layout {
  kClassic = 0,
  kVertical = 1,
  kFocus = 2,
  kDynamic = 3,
  kCompact = 4,
  kMaxValue = kCompact,
};

// Values of prefs::kNtpShortcutsMode. Persisted: never renumber.
enum class ShortcutsMode {
  kMostVisited = 0,
  kMine = 1,
  kMaxValue = kMine,
};

// Values of prefs::kPerformanceMode. Persisted: never renumber.
enum class PerformanceMode {
  kAdaptive = 0,
  kUltraLightweight = 1,
  kBalanced = 2,
  kPerformance = 3,
  kMaxValue = kPerformance,
};

}  // namespace nadhr

#endif  // CHROME_BROWSER_NADHR_NADHR_PREF_NAMES_H_
