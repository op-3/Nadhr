// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CHROME_BROWSER_UI_WEBUI_NADHR_NADHR_PERFORMANCE_UI_H_
#define CHROME_BROWSER_UI_WEBUI_NADHR_NADHR_PERFORMANCE_UI_H_

#include "content/public/browser/web_ui_controller.h"
#include "content/public/browser/webui_config.h"
#include "content/public/common/url_constants.h"

namespace nadhr {

// chrome://nadhr-performance: the Performance Center.
inline constexpr char kPerformanceHost[] = "nadhr-performance";

class PerformanceUI;

class PerformanceUIConfig : public content::DefaultWebUIConfig<PerformanceUI> {
 public:
  PerformanceUIConfig()
      : DefaultWebUIConfig(content::kChromeUIScheme, kPerformanceHost) {}
};

class PerformanceUI : public content::WebUIController {
 public:
  explicit PerformanceUI(content::WebUI* web_ui);
  PerformanceUI(const PerformanceUI&) = delete;
  PerformanceUI& operator=(const PerformanceUI&) = delete;
  ~PerformanceUI() override;
};

}  // namespace nadhr

#endif  // CHROME_BROWSER_UI_WEBUI_NADHR_NADHR_PERFORMANCE_UI_H_
