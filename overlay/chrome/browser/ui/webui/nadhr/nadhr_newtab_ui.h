// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CHROME_BROWSER_UI_WEBUI_NADHR_NADHR_NEWTAB_UI_H_
#define CHROME_BROWSER_UI_WEBUI_NADHR_NADHR_NEWTAB_UI_H_

#include "content/public/browser/web_ui_controller.h"
#include "content/public/browser/webui_config.h"
#include "content/public/common/url_constants.h"

class GURL;

namespace nadhr {

// chrome://nadhr-newtab: Nadhr's New Tab page. search::NewTabURLDetails
// returns it for chrome://newtab (policy and extension overrides still win).
inline constexpr char kNewTabHost[] = "nadhr-newtab";
inline constexpr char kNewTabURL[] = "chrome://nadhr-newtab/";

class NewTabUI;

class NewTabUIConfig : public content::DefaultWebUIConfig<NewTabUI> {
 public:
  NewTabUIConfig() : DefaultWebUIConfig(content::kChromeUIScheme, kNewTabHost) {}
};

class NewTabUI : public content::WebUIController {
 public:
  explicit NewTabUI(content::WebUI* web_ui);
  NewTabUI(const NewTabUI&) = delete;
  NewTabUI& operator=(const NewTabUI&) = delete;
  ~NewTabUI() override;

  static bool IsNewTabPageOrigin(const GURL& url);
};

}  // namespace nadhr

#endif  // CHROME_BROWSER_UI_WEBUI_NADHR_NADHR_NEWTAB_UI_H_
