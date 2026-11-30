// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CHROME_BROWSER_UI_WEBUI_NADHR_NADHR_PERFORMANCE_HANDLER_H_
#define CHROME_BROWSER_UI_WEBUI_NADHR_NADHR_PERFORMANCE_HANDLER_H_

#include "base/values.h"
#include "chrome/browser/task_manager/task_manager_observer.h"
#include "content/public/browser/web_ui_message_handler.h"

namespace nadhr {

// Messages of chrome://nadhr-performance (the Performance Center).
//
// Resource usage comes from Chromium's task manager, observed only while the
// page is open (OnJavascriptAllowed/Disallowed), so the Performance Center
// costs nothing when it is not being looked at.
class PerformanceHandler : public content::WebUIMessageHandler,
                           public task_manager::TaskManagerObserver {
 public:
  PerformanceHandler();
  PerformanceHandler(const PerformanceHandler&) = delete;
  PerformanceHandler& operator=(const PerformanceHandler&) = delete;
  ~PerformanceHandler() override;

  // content::WebUIMessageHandler:
  void RegisterMessages() override;
  void OnJavascriptAllowed() override;
  void OnJavascriptDisallowed() override;

  // task_manager::TaskManagerObserver:
  void OnTasksRefreshed(const task_manager::TaskIdList& task_ids) override;

 private:
  base::DictValue BuildState();
  void HandleGetState(const base::ListValue& args);
  void HandleSetMode(const base::ListValue& args);

  bool observing_ = false;
};

}  // namespace nadhr

#endif  // CHROME_BROWSER_UI_WEBUI_NADHR_NADHR_PERFORMANCE_HANDLER_H_
