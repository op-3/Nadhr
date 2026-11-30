// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CHROME_BROWSER_UI_WEBUI_NADHR_NADHR_NEWTAB_HANDLER_H_
#define CHROME_BROWSER_UI_WEBUI_NADHR_NADHR_NEWTAB_HANDLER_H_

#include <string>

#include "base/memory/weak_ptr.h"
#include "base/values.h"
#include "components/history/core/browser/history_types.h"
#include "content/public/browser/web_ui_message_handler.h"

namespace nadhr {

// Messages of chrome://nadhr-newtab.
class NewTabHandler : public content::WebUIMessageHandler {
 public:
  NewTabHandler();
  NewTabHandler(const NewTabHandler&) = delete;
  NewTabHandler& operator=(const NewTabHandler&) = delete;
  ~NewTabHandler() override;

  // content::WebUIMessageHandler:
  void RegisterMessages() override;
  void OnJavascriptDisallowed() override;

 private:
  void HandleGetState(const base::ListValue& args);
  void OnTopSites(base::Value callback_id, const history::MostVisitedURLList& urls);

  // Navigates this tab to what the user typed, classified exactly like the
  // address bar would (URL or search with the default engine).
  void HandleNavigate(const base::ListValue& args);

  base::WeakPtrFactory<NewTabHandler> weak_factory_{this};
};

}  // namespace nadhr

#endif  // CHROME_BROWSER_UI_WEBUI_NADHR_NADHR_NEWTAB_HANDLER_H_
