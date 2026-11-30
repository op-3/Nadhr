// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CHROME_BROWSER_NADHR_THREAT_PROTECTION_THREAT_BLOCKING_PAGE_H_
#define CHROME_BROWSER_NADHR_THREAT_PROTECTION_THREAT_BLOCKING_PAGE_H_

#include <memory>
#include <string>

#include "chrome/browser/nadhr/threat_protection/threat_list_store.h"
#include "components/security_interstitials/content/security_interstitial_controller_client.h"
#include "components/security_interstitials/content/security_interstitial_page.h"

class GURL;

namespace content {
class BrowserContext;
class WebContents;
}  // namespace content

namespace nadhr::threat_protection {

// Hosts the user chose to open despite the warning, for the rest of the
// browsing session (in memory only, per profile).
bool IsProceededHost(content::BrowserContext* context, const std::string& host);

// "Back to safety" goes back; "continue anyway" (when allowed) remembers the
// matched host for this session and reloads.
class ThreatControllerClient
    : public security_interstitials::SecurityInterstitialControllerClient {
 public:
  ThreatControllerClient(content::WebContents* web_contents,
                         const GURL& request_url,
                         std::string matched_host);
  ~ThreatControllerClient() override;

  // security_interstitials::ControllerClient:
  void Proceed() override;

 private:
  const std::string matched_host_;
};

// The warning shown instead of a page on a threat list. Built on Chromium's
// shared interstitial (interstitial_large.html), which handles right-to-left
// languages from the page locale.
class ThreatBlockingPage : public security_interstitials::SecurityInterstitialPage {
 public:
  ThreatBlockingPage(content::WebContents* web_contents,
                     const GURL& request_url,
                     ThreatMatch match,
                     bool proceed_allowed);
  ~ThreatBlockingPage() override;

  // security_interstitials::SecurityInterstitialPage:
  void OnInterstitialClosing() override {}

 protected:
  void CommandReceived(const std::string& command) override;
  void PopulateInterstitialStrings(base::DictValue& load_time_data) override;

 private:
  const ThreatMatch match_;
  const bool proceed_allowed_;
};

}  // namespace nadhr::threat_protection

#endif  // CHROME_BROWSER_NADHR_THREAT_PROTECTION_THREAT_BLOCKING_PAGE_H_
