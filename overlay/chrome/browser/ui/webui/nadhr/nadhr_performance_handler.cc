// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chrome/browser/ui/webui/nadhr/nadhr_performance_handler.h"

#include <algorithm>
#include <vector>

#include "base/byte_size.h"
#include "base/functional/bind.h"
#include "base/system/sys_info.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/nadhr/nadhr_pref_names.h"
#include "chrome/browser/task_manager/providers/task.h"
#include "chrome/browser/task_manager/task_manager_interface.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface_iterator.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "components/prefs/pref_service.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_ui.h"

namespace nadhr {

namespace {

constexpr base::TimeDelta kRefresh = base::Seconds(2);
constexpr size_t kMaxRows = 30;

const char* TypeName(task_manager::Task::Type type) {
  switch (type) {
    case task_manager::Task::BROWSER:
      return "browser";
    case task_manager::Task::GPU:
      return "gpu";
    case task_manager::Task::RENDERER:
      return "tab";
    case task_manager::Task::EXTENSION:
      return "extension";
    case task_manager::Task::UTILITY:
      return "utility";
    default:
      return "other";
  }
}

}  // namespace

PerformanceHandler::PerformanceHandler()
    : task_manager::TaskManagerObserver(
          kRefresh,
          task_manager::REFRESH_TYPE_CPU | task_manager::REFRESH_TYPE_MEMORY_FOOTPRINT) {}

PerformanceHandler::~PerformanceHandler() {
  OnJavascriptDisallowed();
}

void PerformanceHandler::RegisterMessages() {
  web_ui()->RegisterMessageCallback(
      "getPerformanceState",
      base::BindRepeating(&PerformanceHandler::HandleGetState, base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "setPerformanceMode",
      base::BindRepeating(&PerformanceHandler::HandleSetMode, base::Unretained(this)));
}

void PerformanceHandler::OnJavascriptAllowed() {
  if (!observing_) {
    observing_ = true;
    task_manager::TaskManagerInterface::GetTaskManager()->AddObserver(this);
  }
}

void PerformanceHandler::OnJavascriptDisallowed() {
  if (observing_) {
    observing_ = false;
    task_manager::TaskManagerInterface::GetTaskManager()->RemoveObserver(this);
  }
}

base::DictValue PerformanceHandler::BuildState() {
  PrefService* local_state = g_browser_process->local_state();
  int open = 0;
  int sleeping = 0;
  ForEachCurrentBrowserWindowInterfaceOrderedByActivation(
      [&](BrowserWindowInterface* browser) {
        TabStripModel* tabs = browser->GetTabStripModel();
        for (int i = 0; tabs && i < tabs->count(); ++i) {
          ++open;
          if (tabs->GetWebContentsAt(i)->WasDiscarded()) {
            ++sleeping;
          }
        }
        return true;
      });
  return base::DictValue()
      .Set("mode", local_state->GetInteger(prefs::kPerformanceMode))
      .Set("modeManaged", local_state->IsManagedPreference(prefs::kPerformanceMode))
      .Set("totalMemory",
           static_cast<double>(base::SysInfo::AmountOfTotalPhysicalMemory().InBytes()))
      .Set("availableMemory",
           static_cast<double>(base::SysInfo::AmountOfAvailablePhysicalMemory().InBytes()))
      .Set("openTabs", open)
      .Set("sleepingTabs", sleeping);
}

void PerformanceHandler::HandleGetState(const base::ListValue& args) {
  if (args.empty()) {
    return;
  }
  AllowJavascript();
  ResolveJavascriptCallback(args[0], BuildState());
}

void PerformanceHandler::HandleSetMode(const base::ListValue& args) {
  PrefService* local_state = g_browser_process->local_state();
  if (args.empty() || !args[0].is_int() ||
      local_state->IsManagedPreference(prefs::kPerformanceMode)) {
    return;
  }
  const int mode = args[0].GetInt();
  if (mode >= 0 && mode <= static_cast<int>(PerformanceMode::kMaxValue)) {
    // nadhr::PerformanceModeManager applies it.
    local_state->SetInteger(prefs::kPerformanceMode, mode);
  }
}

void PerformanceHandler::OnTasksRefreshed(const task_manager::TaskIdList& task_ids) {
  if (!IsJavascriptAllowed()) {
    return;
  }
  struct Row {
    task_manager::TaskId id;
    double memory;
  };
  std::vector<Row> rows;
  for (task_manager::TaskId id : task_ids) {
    const auto memory = observed_task_manager()->GetMemoryFootprintUsage(id);
    rows.push_back({id, memory ? static_cast<double>(memory->InBytes()) : 0.0});
  }
  std::ranges::sort(rows, [](const Row& a, const Row& b) { return a.memory > b.memory; });
  base::ListValue list;
  for (const Row& row : rows) {
    if (list.size() >= kMaxRows) {
      break;
    }
    list.Append(base::DictValue()
                    .Set("title", observed_task_manager()->GetTitle(row.id))
                    .Set("type", TypeName(observed_task_manager()->GetType(row.id)))
                    .Set("memory", row.memory)
                    .Set("cpu", observed_task_manager()->GetPlatformIndependentCPUUsage(row.id)));
  }
  FireWebUIListener("performance-tasks", list, BuildState());
}

}  // namespace nadhr
