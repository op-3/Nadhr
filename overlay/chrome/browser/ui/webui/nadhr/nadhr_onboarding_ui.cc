// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chrome/browser/ui/webui/nadhr/nadhr_onboarding_ui.h"

#include <memory>

#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/webui/nadhr/nadhr_onboarding_handler.h"
#include "chrome/browser/ui/webui/nadhr/nadhr_webui_strings.h"
#include "chrome/browser/ui/webui/settings/import_data_handler.h"
#include "chrome/browser/ui/webui/settings/settings_default_browser_handler.h"
#include "chrome/browser/ui/webui/theme_source.h"
#include "chrome/grit/nadhr_webui_resources.h"
#include "chrome/grit/nadhr_webui_resources_map.h"
#include "content/public/browser/url_data_source.h"
#include "content/public/browser/web_ui.h"
#include "content/public/browser/web_ui_data_source.h"
#include "ui/webui/webui_util.h"

namespace nadhr {

OnboardingUI::OnboardingUI(content::WebUI* web_ui)
    : content::WebUIController(web_ui) {
  Profile* profile = Profile::FromWebUI(web_ui);
  content::WebUIDataSource* source =
      content::WebUIDataSource::CreateAndAdd(profile, kOnboardingHost);
  // Standard WebUI module setup: strict CSP with Trusted Types.
  webui::SetupWebUIDataSource(source, kNadhrWebuiResources,
                              IDR_NADHR_ONBOARDING_ONBOARDING_HTML);
  source->AddLocalizedStrings(kOnboardingStrings);
  // chrome://theme/colors.css, so the page follows the browser theme.
  content::URLDataSource::Add(profile, std::make_unique<ThemeSource>(profile));

  web_ui->AddMessageHandler(std::make_unique<OnboardingHandler>());
  // Reused as-is from Settings: same messages, same safeguards.
  web_ui->AddMessageHandler(std::make_unique<settings::ImportDataHandler>());
  web_ui->AddMessageHandler(std::make_unique<settings::DefaultBrowserHandler>());
}

OnboardingUI::~OnboardingUI() = default;

}  // namespace nadhr
