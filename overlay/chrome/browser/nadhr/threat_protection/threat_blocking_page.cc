// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chrome/browser/nadhr/threat_protection/threat_blocking_page.h"

#include <set>
#include <utility>

#include "base/strings/escape.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/utf_string_conversions.h"
#include "base/supports_user_data.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/common/webui_url_constants.h"
#include "chrome/grit/nadhr_strings.h"
#include "components/security_interstitials/core/controller_client.h"
#include "components/security_interstitials/content/settings_page_helper.h"
#include "components/security_interstitials/core/metrics_helper.h"
#include "content/public/browser/browser_context.h"
#include "content/public/browser/web_contents.h"
#include "ui/base/l10n/l10n_util.h"
#include "url/gurl.h"

namespace nadhr::threat_protection {

namespace {

const char kProceededHostsKey[] = "nadhr_threat_protection_proceeded_hosts";

struct ProceededHosts : base::SupportsUserData::Data {
  std::set<std::string> hosts;
};

ProceededHosts* GetProceededHosts(content::BrowserContext* context, bool create) {
  auto* data = static_cast<ProceededHosts*>(context->GetUserData(kProceededHostsKey));
  if (!data && create) {
    auto owned = std::make_unique<ProceededHosts>();
    data = owned.get();
    context->SetUserData(kProceededHostsKey, std::move(owned));
  }
  return data;
}

std::unique_ptr<security_interstitials::MetricsHelper> CreateMetricsHelper(const GURL& url) {
  security_interstitials::MetricsHelper::ReportDetails settings;
  settings.metric_prefix = "nadhr_threat";
  return std::make_unique<security_interstitials::MetricsHelper>(url, settings, nullptr);
}

std::u16string Escaped(const std::u16string& text) {
  return base::EscapeForHTML(text);
}

}  // namespace

bool IsProceededHost(content::BrowserContext* context, const std::string& host) {
  const ProceededHosts* data = GetProceededHosts(context, /*create=*/false);
  return data && data->hosts.contains(host);
}

ThreatControllerClient::ThreatControllerClient(content::WebContents* web_contents,
                                               const GURL& request_url,
                                               std::string matched_host)
    : security_interstitials::SecurityInterstitialControllerClient(
          web_contents,
          CreateMetricsHelper(request_url),
          Profile::FromBrowserContext(web_contents->GetBrowserContext())->GetPrefs(),
          g_browser_process->GetApplicationLocale(),
          GURL(chrome::kChromeUINewTabURL),
          /*settings_page_helper=*/nullptr),
      matched_host_(std::move(matched_host)) {}

ThreatControllerClient::~ThreatControllerClient() = default;

void ThreatControllerClient::Proceed() {
  GetProceededHosts(web_contents()->GetBrowserContext(), /*create=*/true)
      ->hosts.insert(matched_host_);
  Reload();
}

ThreatBlockingPage::ThreatBlockingPage(content::WebContents* web_contents,
                                       const GURL& request_url,
                                       ThreatMatch match,
                                       bool proceed_allowed)
    : SecurityInterstitialPage(
          web_contents,
          request_url,
          std::make_unique<ThreatControllerClient>(web_contents, request_url, match.host)),
      match_(std::move(match)),
      proceed_allowed_(proceed_allowed) {}

ThreatBlockingPage::~ThreatBlockingPage() = default;

void ThreatBlockingPage::CommandReceived(const std::string& command) {
  int cmd = 0;
  if (!base::StringToInt(command, &cmd)) {
    return;  // e.g. "pageLoadComplete"; commands come from a renderer.
  }
  switch (cmd) {
    case security_interstitials::CMD_DONT_PROCEED:
      controller()->GoBack();
      break;
    case security_interstitials::CMD_PROCEED:
      // Enforced here, not only in the page: a policy that disables
      // "continue anyway" must hold even if the page is tampered with.
      if (proceed_allowed_) {
        controller()->Proceed();
      }
      break;
    default:
      break;  // Nothing else is offered on this page.
  }
}

void ThreatBlockingPage::PopulateInterstitialStrings(base::DictValue& load_time_data) {
  const std::u16string host = base::UTF8ToUTF16(match_.host);
  // Keys required by interstitial_large.js for the SAFEBROWSING styling (red
  // warning); none of Google Safe Browsing's text or behaviour is used.
  load_time_data.Set("type", "SAFEBROWSING");
  load_time_data.Set("billing", false);
  load_time_data.Set("overridable", proceed_allowed_);
  load_time_data.Set("hide_primary_button", false);
  load_time_data.Set("optInLink", "");
  load_time_data.Set("enhancedProtectionMessage", "");

  load_time_data.Set("tabTitle", l10n_util::GetStringUTF16(IDS_NADHR_THREAT_TITLE));
  load_time_data.Set("heading", l10n_util::GetStringUTF16(IDS_NADHR_THREAT_HEADING));
  // These keys are inserted as HTML by the template: escape everything.
  load_time_data.Set("primaryParagraph",
                     Escaped(l10n_util::GetStringFUTF16(IDS_NADHR_THREAT_PRIMARY, host)));
  std::u16string explanation = Escaped(l10n_util::GetStringFUTF16(
      IDS_NADHR_THREAT_EXPLANATION, base::UTF8ToUTF16(match_.list)));
  if (!match_.attribution.empty()) {
    explanation += u"<br><br>" + Escaped(base::UTF8ToUTF16(match_.attribution));
  }
  load_time_data.Set("explanationParagraph", explanation);
  load_time_data.Set("finalParagraph",
                     proceed_allowed_
                         ? u"<a href=\"#\" id=\"proceed-link\">" +
                               Escaped(l10n_util::GetStringFUTF16(IDS_NADHR_THREAT_PROCEED,
                                                                  host)) +
                               u"</a>"
                         : Escaped(l10n_util::GetStringUTF16(IDS_NADHR_THREAT_PROCEED_DISABLED)));
  load_time_data.Set("primaryButtonText", l10n_util::GetStringUTF16(IDS_NADHR_THREAT_BACK));
  load_time_data.Set("proceedButtonText",
                     l10n_util::GetStringFUTF16(IDS_NADHR_THREAT_PROCEED, host));
  load_time_data.Set("openDetails", l10n_util::GetStringUTF16(IDS_NADHR_THREAT_DETAILS));
  load_time_data.Set("closeDetails", l10n_util::GetStringUTF16(IDS_NADHR_THREAT_HIDE_DETAILS));
}

}  // namespace nadhr::threat_protection
