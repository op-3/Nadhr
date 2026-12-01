// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chrome/browser/ui/webui/nadhr/nadhr_newtab_handler.h"

#include <string>
#include <utility>

#include "base/functional/bind.h"
#include "base/memory/scoped_refptr.h"
#include "base/strings/utf_string_conversions.h"
#include "chrome/browser/autocomplete/autocomplete_classifier_factory.h"
#include "chrome/browser/history/top_sites_factory.h"
#include "chrome/browser/nadhr/nadhr_pref_names.h"
#include "chrome/browser/profiles/profile.h"
#include "components/history/core/browser/top_sites.h"
#include "components/omnibox/browser/autocomplete_classifier.h"
#include "components/omnibox/browser/autocomplete_match.h"
#include "components/prefs/pref_service.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_ui.h"
#include "content/public/common/referrer.h"
#include "content/public/common/url_constants.h"
#include "third_party/metrics_proto/omnibox_event.pb.h"
#include "ui/base/page_transition_types.h"
#include "url/gurl.h"
#include "url/url_constants.h"

namespace nadhr {

namespace {

constexpr size_t kMaxTiles = 8;
constexpr size_t kMaxInputLength = 2048;

}  // namespace

NewTabHandler::NewTabHandler() = default;
NewTabHandler::~NewTabHandler() = default;

void NewTabHandler::RegisterMessages() {
  web_ui()->RegisterMessageCallback(
      "getNewTabState",
      base::BindRepeating(&NewTabHandler::HandleGetState, base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "newTabNavigate",
      base::BindRepeating(&NewTabHandler::HandleNavigate, base::Unretained(this)));
}

void NewTabHandler::OnJavascriptDisallowed() {
  weak_factory_.InvalidateWeakPtrs();
}

void NewTabHandler::HandleGetState(const base::ListValue& args) {
  if (args.empty()) {
    return;
  }
  AllowJavascript();
  Profile* profile = Profile::FromWebUI(web_ui());
  const PrefService& prefs = *profile->GetPrefs();
  // Customize Nadhr > New Tab: no shortcuts, or the user's own list; neither
  // needs history.
  if (!prefs.GetBoolean(prefs::kNtpShortcutsVisible) ||
      prefs.GetInteger(prefs::kNtpShortcutsMode) ==
          static_cast<int>(ShortcutsMode::kMine)) {
    OnTopSites(args[0].Clone(), {});
    return;
  }
  scoped_refptr<history::TopSites> top_sites = TopSitesFactory::GetForProfile(profile);
  if (!top_sites) {
    OnTopSites(args[0].Clone(), {});
    return;
  }
  top_sites->GetMostVisitedURLs(base::BindOnce(
      &NewTabHandler::OnTopSites, weak_factory_.GetWeakPtr(), args[0].Clone()));
}

void NewTabHandler::OnTopSites(base::Value callback_id,
                               const history::MostVisitedURLList& urls) {
  Profile* profile = Profile::FromWebUI(web_ui());
  const PrefService& prefs = *profile->GetPrefs();
  const bool visible = prefs.GetBoolean(prefs::kNtpShortcutsVisible);
  const bool mine = prefs.GetInteger(prefs::kNtpShortcutsMode) ==
                    static_cast<int>(ShortcutsMode::kMine);
  base::ListValue tiles;
  if (visible && mine) {
    // Validated when saved (CustomizeHandler::HandleSetShortcuts).
    tiles = prefs.GetList(prefs::kNtpShortcuts).Clone();
  }
  for (const history::MostVisitedURL& site : urls) {
    if (tiles.size() >= kMaxTiles) {
      break;
    }
    if (!site.url.SchemeIsHTTPOrHTTPS()) {
      continue;
    }
    tiles.Append(base::DictValue().Set("url", site.url.spec()).Set("title", site.title));
  }
  ResolveJavascriptCallback(
      callback_id,
      base::DictValue()
          .Set("tiles", std::move(tiles))
          .Set("shortcutsVisible", visible)
          .Set("shortcutsMode", prefs.GetInteger(prefs::kNtpShortcutsMode))
          .Set("layout", profile->GetPrefs()->GetInteger(prefs::kLayout)));
}

void NewTabHandler::HandleNavigate(const base::ListValue& args) {
  if (args.empty() || !args[0].is_string() || args[0].GetString().empty() ||
      args[0].GetString().size() > kMaxInputLength) {
    return;
  }
  Profile* profile = Profile::FromWebUI(web_ui());
  AutocompleteMatch match;
  AutocompleteClassifierFactory::GetForProfile(profile)->Classify(
      base::UTF8ToUTF16(args[0].GetString()), /*in_keyword_mode=*/false,
      /*allow_exact_keyword_match=*/false, metrics::OmniboxEventProto::NTP_REALBOX,
      &match, /*alternate_nav_url=*/nullptr);
  const GURL& url = match.destination_url;
  // Only ordinary web pages and browser pages: never javascript:, data: or
  // file: from a page-controlled message.
  if (!url.is_valid() || !(url.SchemeIsHTTPOrHTTPS() ||
                           url.SchemeIs(content::kChromeUIScheme))) {
    return;
  }
  web_ui()->GetWebContents()->GetController().LoadURL(
      url, content::Referrer(), ui::PAGE_TRANSITION_TYPED, std::string());
}

}  // namespace nadhr
