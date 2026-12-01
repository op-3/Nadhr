// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chrome/browser/ui/webui/nadhr/nadhr_newtab_ui.h"

#include <memory>

#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/webui/favicon_source.h"
#include "chrome/browser/ui/webui/nadhr/nadhr_customize_handler.h"
#include "chrome/browser/ui/webui/nadhr/nadhr_newtab_handler.h"
#include "chrome/browser/ui/webui/nadhr/nadhr_webui_strings.h"
#include "chrome/browser/ui/webui/theme_source.h"
#include "chrome/grit/nadhr_webui_resources.h"
#include "chrome/grit/nadhr_webui_resources_map.h"
#include "components/favicon_base/favicon_url_parser.h"
#include "content/public/browser/url_data_source.h"
#include "content/public/browser/web_ui.h"
#include "content/public/browser/web_ui_data_source.h"
#include "services/network/public/mojom/content_security_policy.mojom.h"
#include "ui/webui/webui_util.h"
#include "url/gurl.h"

namespace nadhr {

NewTabUI::NewTabUI(content::WebUI* web_ui) : content::WebUIController(web_ui) {
  Profile* profile = Profile::FromWebUI(web_ui);
  content::WebUIDataSource* source =
      content::WebUIDataSource::CreateAndAdd(profile, kNewTabHost);
  webui::SetupWebUIDataSource(source, kNadhrWebuiResources,
                              IDR_NADHR_NEWTAB_NEWTAB_HTML);
  source->AddLocalizedStrings(kNewtabStrings);
  // Shortcut icons come from chrome://favicon2 (local favicon database).
  source->OverrideContentSecurityPolicy(
      network::mojom::CSPDirectiveName::ImgSrc,
      "img-src chrome://favicon2 chrome://theme 'self' data:;");
  content::URLDataSource::Add(profile, std::make_unique<ThemeSource>(profile));
  content::URLDataSource::Add(
      profile, std::make_unique<FaviconSource>(profile, chrome::FaviconUrlFormat::kFavicon2));
  web_ui->AddMessageHandler(std::make_unique<NewTabHandler>());
  // Customize Nadhr panel (shared/customize_panel.js), opened from the page.
  web_ui->AddMessageHandler(std::make_unique<CustomizeHandler>());
}

NewTabUI::~NewTabUI() = default;

// static
bool NewTabUI::IsNewTabPageOrigin(const GURL& url) {
  return url.SchemeIs(content::kChromeUIScheme) && url.host() == kNewTabHost;
}

}  // namespace nadhr
