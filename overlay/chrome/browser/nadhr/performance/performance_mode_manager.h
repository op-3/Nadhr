// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CHROME_BROWSER_NADHR_PERFORMANCE_PERFORMANCE_MODE_MANAGER_H_
#define CHROME_BROWSER_NADHR_PERFORMANCE_PERFORMANCE_MODE_MANAGER_H_

#include <optional>

#include "base/memory/raw_ptr.h"
#include "base/power_monitor/power_observer.h"
#include "base/time/time.h"
#include "base/timer/timer.h"
#include "chrome/browser/nadhr/nadhr_pref_names.h"
#include "components/prefs/pref_change_registrar.h"

class PrefService;

namespace nadhr {

// The settings a performance mode is made of. Everything here is an existing
// Chromium mechanism; no protection is ever relaxed (tabs that play audio,
// capture media, have unsaved form input, are pinned or visible are never
// discarded, in any mode: see DiscardEligibilityPolicy).
struct PerformanceSettings {
  bool memory_saver = false;
  int memory_saver_aggressiveness = 1;  // MemorySaverModeAggressiveness.
  int battery_saver_state = 1;          // BatterySaverModeState.
  bool tab_freezing = true;
  // Overrides Memory Saver's fixed 2-6 h before inactive tabs sleep.
  std::optional<base::TimeDelta> time_before_discard;

  bool operator==(const PerformanceSettings&) const = default;
};

// The settings for `mode`, given the device and its current state.
// `total_ram_gib` is installed RAM; `under_pressure` means available memory
// stayed below 15%.
PerformanceSettings SettingsForMode(PerformanceMode mode,
                                    double total_ram_gib,
                                    bool on_battery,
                                    bool under_pressure);

// The Adaptive Resource Engine. Browser-wide; owned by
// ChromeBrowserMainExtraPartsPerformanceManager.
//
// When the mode changes (prefs::kPerformanceMode), it writes Chromium's own
// Memory Saver, Energy Saver and tab freezing prefs, which apply live and stay
// visible in Settings > Performance. Prefs set by enterprise policy are never
// written. Moment-to-moment adaptation (battery, memory pressure) only moves
// the in-memory time before inactive tabs sleep, so it never rewrites the
// user's saved settings.
class PerformanceModeManager : public base::PowerStateObserver {
 public:
  explicit PerformanceModeManager(PrefService* local_state);
  PerformanceModeManager(const PerformanceModeManager&) = delete;
  PerformanceModeManager& operator=(const PerformanceModeManager&) = delete;
  ~PerformanceModeManager() override;

  // Call once Memory Saver's policy exists (after
  // UserPerformanceTuningManager::Start()).
  void Start();

  // base::PowerStateObserver:
  void OnBatteryPowerStatusChange(BatteryPowerStatus status) override;

 private:
  PerformanceMode mode() const;
  PerformanceSettings CurrentSettings() const;
  // Writes the persistent part (stock prefs). Only on a mode change.
  void OnModeChanged();
  // Applies the transient part (time before tabs sleep).
  void ApplyDiscardTime();
  void SampleMemory();

  const raw_ptr<PrefService> local_state_;
  PrefChangeRegistrar registrar_;
  base::RepeatingTimer memory_timer_;
  double total_ram_gib_ = 0;
  bool on_battery_ = false;
  int low_memory_samples_ = 0;
  bool under_pressure_ = false;
  base::TimeTicks last_low_memory_;
  bool started_ = false;
};

}  // namespace nadhr

#endif  // CHROME_BROWSER_NADHR_PERFORMANCE_PERFORMANCE_MODE_MANAGER_H_
