// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CHROME_BROWSER_UI_WEBUI_NADHR_NADHR_ONBOARDING_HANDLER_H_
#define CHROME_BROWSER_UI_WEBUI_NADHR_NADHR_ONBOARDING_HANDLER_H_

#include "base/values.h"
#include "content/public/browser/web_ui_message_handler.h"

class Profile;

namespace nadhr {

// Messages of chrome://nadhr-welcome. One typed message per setting: the page
// can never name a pref. Every argument is validated here, because the page
// is a renderer and must not be trusted. Settings controlled by enterprise
// policy are reported as managed and never written.
class OnboardingHandler : public content::WebUIMessageHandler {
 public:
  OnboardingHandler();
  OnboardingHandler(const OnboardingHandler&) = delete;
  OnboardingHandler& operator=(const OnboardingHandler&) = delete;
  ~OnboardingHandler() override;

  // content::WebUIMessageHandler:
  void RegisterMessages() override;

 private:
  Profile* profile();
  base::DictValue BuildState();

  void HandleGetState(const base::ListValue& args);
  void HandleSaveStep(const base::ListValue& args);
  void HandleSetLanguage(const base::ListValue& args);
  void HandleSetLayout(const base::ListValue& args);
  void HandleSetTheme(const base::ListValue& args);
  void HandleSetSearchEngine(const base::ListValue& args);
  void HandleSetThreatProtection(const base::ListValue& args);
  void HandleSetBlockThirdPartyCookies(const base::ListValue& args);
  void HandleSetPerformanceMode(const base::ListValue& args);
  void HandleComplete(const base::ListValue& args);
};

}  // namespace nadhr

#endif  // CHROME_BROWSER_UI_WEBUI_NADHR_NADHR_ONBOARDING_HANDLER_H_
