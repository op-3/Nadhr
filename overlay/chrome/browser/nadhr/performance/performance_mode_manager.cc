// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chrome/browser/nadhr/performance/performance_mode_manager.h"

#include <algorithm>

#include "base/byte_size.h"
#include "base/functional/bind.h"
#include "base/power_monitor/power_monitor.h"
#include "base/system/sys_info.h"
#include "chrome/browser/performance_manager/policies/memory_saver_mode_policy.h"
#include "components/performance_manager/public/user_tuning/prefs.h"
#include "components/prefs/pref_service.h"

namespace nadhr {

namespace {

namespace tuning = performance_manager::user_tuning::prefs;

constexpr base::TimeDelta kSampleInterval = base::Seconds(45);
// Available memory below this share of RAM, for two samples in a row, counts
// as memory pressure.
constexpr double kLowMemoryShare = 0.15;
constexpr int kLowMemorySamples = 2;
constexpr base::TimeDelta kPressureRecovery = base::Minutes(5);

// Proposed values; to be tuned with the benchmarks in docs/PERFORMANCE.md.
constexpr base::TimeDelta kUltraDiscard = base::Minutes(30);
constexpr base::TimeDelta kMidRamDiscard = base::Hours(1);
constexpr base::TimeDelta kPressureDiscard = base::Minutes(15);

PerformanceSettings Ultra() {
  return {.memory_saver = true,
          .memory_saver_aggressiveness =
              static_cast<int>(tuning::MemorySaverModeAggressiveness::kAggressive),
          .battery_saver_state =
              static_cast<int>(tuning::BatterySaverModeState::kEnabledOnBattery),
          .tab_freezing = true,
          .time_before_discard = kUltraDiscard};
}

PerformanceSettings Balanced() {
  return {.memory_saver = true,
          .memory_saver_aggressiveness =
              static_cast<int>(tuning::MemorySaverModeAggressiveness::kMedium),
          .battery_saver_state =
              static_cast<int>(tuning::BatterySaverModeState::kEnabledBelowThreshold),
          .tab_freezing = true};
}

void SetIntUnlessManaged(PrefService* prefs, const char* name, int value) {
  if (!prefs->IsManagedPreference(name)) {
    prefs->SetInteger(name, value);
  }
}

}  // namespace

PerformanceSettings SettingsForMode(PerformanceMode mode,
                                    double total_ram_gib,
                                    bool on_battery,
                                    bool under_pressure) {
  switch (mode) {
    case PerformanceMode::kPerformance:
      return {.memory_saver = false,
              .battery_saver_state = static_cast<int>(
                  tuning::BatterySaverModeState::kEnabledBelowThreshold),
              .tab_freezing = false};
    case PerformanceMode::kBalanced:
      return Balanced();
    case PerformanceMode::kUltraLightweight:
      return Ultra();
    case PerformanceMode::kAdaptive: {
      PerformanceSettings s;
      if (total_ram_gib <= 4.5) {
        s = Ultra();
      } else if (total_ram_gib <= 8.5) {
        s = Ultra();
        s.battery_saver_state =
            static_cast<int>(tuning::BatterySaverModeState::kEnabledBelowThreshold);
        s.time_before_discard = kMidRamDiscard;
      } else {
        s = Balanced();
      }
      if (on_battery) {
        // One step more frugal on battery.
        s.time_before_discard =
            s.time_before_discard ? *s.time_before_discard / 2 : base::Hours(2);
      }
      if (under_pressure) {
        s.time_before_discard = std::min(
            s.time_before_discard.value_or(kPressureDiscard), kPressureDiscard);
      }
      return s;
    }
  }
  return Balanced();
}

PerformanceModeManager::PerformanceModeManager(PrefService* local_state)
    : local_state_(local_state) {}

PerformanceModeManager::~PerformanceModeManager() {
  if (started_) {
    base::PowerMonitor::GetInstance()->RemovePowerStateObserver(this);
  }
}

void PerformanceModeManager::Start() {
  started_ = true;
  total_ram_gib_ = base::SysInfo::AmountOfTotalPhysicalMemory().InGiBF();
  on_battery_ = base::PowerMonitor::GetInstance()
                    ->AddPowerStateObserverAndReturnBatteryPowerStatus(this) ==
                BatteryPowerStatus::kBatteryPower;
  registrar_.Init(local_state_);
  registrar_.Add(prefs::kPerformanceMode,
                 base::BindRepeating(&PerformanceModeManager::OnModeChanged,
                                     base::Unretained(this)));
  memory_timer_.Start(FROM_HERE, kSampleInterval,
                      base::BindRepeating(&PerformanceModeManager::SampleMemory,
                                          base::Unretained(this)));
  if (local_state_->GetInteger(prefs::kPerformanceModeApplied) !=
      static_cast<int>(mode())) {
    OnModeChanged();  // First run, or the mode changed while not running.
  } else {
    ApplyDiscardTime();  // Persistent prefs are already in place.
  }
}

PerformanceMode PerformanceModeManager::mode() const {
  return static_cast<PerformanceMode>(
      std::clamp(local_state_->GetInteger(prefs::kPerformanceMode), 0,
                 static_cast<int>(PerformanceMode::kMaxValue)));
}

PerformanceSettings PerformanceModeManager::CurrentSettings() const {
  return SettingsForMode(mode(), total_ram_gib_, on_battery_, under_pressure_);
}

void PerformanceModeManager::OnModeChanged() {
  // The persistent prefs use the device's resting state (not battery or
  // pressure, which are transient).
  const PerformanceSettings s =
      SettingsForMode(mode(), total_ram_gib_, /*on_battery=*/false,
                      /*under_pressure=*/false);
  SetIntUnlessManaged(
      local_state_, tuning::kMemorySaverModeState,
      static_cast<int>(s.memory_saver ? tuning::MemorySaverModeState::kEnabled
                                      : tuning::MemorySaverModeState::kDisabled));
  SetIntUnlessManaged(local_state_, tuning::kMemorySaverModeAggressiveness,
                      s.memory_saver_aggressiveness);
  SetIntUnlessManaged(local_state_, tuning::kBatterySaverModeState,
                      s.battery_saver_state);
  if (!local_state_->IsManagedPreference(tuning::kTabFreezingEnabled)) {
    local_state_->SetBoolean(tuning::kTabFreezingEnabled, s.tab_freezing);
  }
  local_state_->SetInteger(prefs::kPerformanceModeApplied, static_cast<int>(mode()));
  ApplyDiscardTime();
}

void PerformanceModeManager::ApplyDiscardTime() {
  auto* policy = performance_manager::policies::MemorySaverModePolicy::GetInstance();
  if (policy) {
    policy->SetTimeBeforeDiscardOverride(CurrentSettings().time_before_discard);
  }
}

void PerformanceModeManager::OnBatteryPowerStatusChange(BatteryPowerStatus status) {
  const bool on_battery = status == BatteryPowerStatus::kBatteryPower;
  if (on_battery != on_battery_) {
    on_battery_ = on_battery;
    ApplyDiscardTime();
  }
}

void PerformanceModeManager::SampleMemory() {
  const double total = base::SysInfo::AmountOfTotalPhysicalMemory().InBytesF();
  const double available = base::SysInfo::AmountOfAvailablePhysicalMemory().InBytesF();
  const base::TimeTicks now = base::TimeTicks::Now();
  if (total > 0 && available / total < kLowMemoryShare) {
    low_memory_samples_++;
    last_low_memory_ = now;
  } else {
    low_memory_samples_ = 0;
  }
  const bool pressure =
      low_memory_samples_ >= kLowMemorySamples ||
      (under_pressure_ && now - last_low_memory_ < kPressureRecovery);
  if (pressure != under_pressure_) {
    under_pressure_ = pressure;
    ApplyDiscardTime();
  }
}

}  // namespace nadhr
