// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CHROME_BROWSER_UI_WEBUI_NADHR_NADHR_ONBOARDING_UI_H_
#define CHROME_BROWSER_UI_WEBUI_NADHR_NADHR_ONBOARDING_UI_H_

#include "content/public/browser/web_ui_controller.h"
#include "content/public/browser/webui_config.h"
#include "content/public/common/url_constants.h"

namespace nadhr {

// chrome://nadhr-welcome: the first-run onboarding. ("welcome" itself is
// reserved: StartupTabProvider drops it.)
inline constexpr char kOnboardingHost[] = "nadhr-welcome";
inline constexpr char kOnboardingURL[] = "chrome://nadhr-welcome/";

class OnboardingUI;

class OnboardingUIConfig : public content::DefaultWebUIConfig<OnboardingUI> {
 public:
  OnboardingUIConfig()
      : DefaultWebUIConfig(content::kChromeUIScheme, kOnboardingHost) {}
};

class OnboardingUI : public content::WebUIController {
 public:
  explicit OnboardingUI(content::WebUI* web_ui);
  OnboardingUI(const OnboardingUI&) = delete;
  OnboardingUI& operator=(const OnboardingUI&) = delete;
  ~OnboardingUI() override;
};

}  // namespace nadhr

#endif  // CHROME_BROWSER_UI_WEBUI_NADHR_NADHR_ONBOARDING_UI_H_
