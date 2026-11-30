// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chrome/browser/nadhr/threat_protection/threat_navigation_throttle.h"

#include <memory>
#include <string>
#include <utility>

#include "base/functional/bind.h"
#include "base/strings/string_util.h"
#include "chrome/browser/nadhr/nadhr_pref_names.h"
#include "chrome/browser/nadhr/threat_protection/threat_blocking_page.h"
#include "chrome/browser/nadhr/threat_protection/threat_list_store.h"
#include "chrome/browser/nadhr/threat_protection/threat_list_updater.h"
#include "chrome/browser/profiles/profile.h"
#include "components/prefs/pref_service.h"
#include "components/security_interstitials/content/security_interstitial_tab_helper.h"
#include "content/public/browser/navigation_handle.h"
#include "content/public/browser/navigation_throttle_registry.h"
#include "content/public/browser/web_contents.h"
#include "net/base/net_errors.h"
#include "url/gurl.h"

namespace nadhr::threat_protection {

namespace {

Profile* ProfileFor(content::NavigationHandle& handle) {
  return Profile::FromBrowserContext(handle.GetWebContents()->GetBrowserContext());
}

// Policy allowlist: the host or any parent domain is listed.
bool IsAllowlisted(const PrefService& prefs, const std::string& host) {
  for (const base::Value& entry : prefs.GetList(prefs::kThreatProtectionAllowlist)) {
    if (!entry.is_string()) {
      continue;
    }
    const std::string domain = base::ToLowerASCII(entry.GetString());
    if (!domain.empty() &&
        (host == domain || base::EndsWith(host, "." + domain))) {
      return true;
    }
  }
  return false;
}

}  // namespace

// static
void ThreatNavigationThrottle::MaybeCreateAndAdd(
    content::NavigationThrottleRegistry& registry) {
  Profile* profile = ProfileFor(registry.GetNavigationHandle());
  if (!profile->GetPrefs()->GetBoolean(prefs::kThreatProtectionEnabled)) {
    return;
  }
  ThreatListStore::Get()->EnsureLoaded();
  StartThreatListUpdates();  // Once per session; no-op unless set by policy.
  registry.AddThrottle(std::make_unique<ThreatNavigationThrottle>(registry));
}

ThreatNavigationThrottle::ThreatNavigationThrottle(
    content::NavigationThrottleRegistry& registry)
    : content::NavigationThrottle(registry) {}

ThreatNavigationThrottle::~ThreatNavigationThrottle() = default;

content::NavigationThrottle::ThrottleCheckResult
ThreatNavigationThrottle::WillStartRequest() {
  return CheckOrWait();
}

content::NavigationThrottle::ThrottleCheckResult
ThreatNavigationThrottle::WillRedirectRequest() {
  return CheckOrWait();
}

content::NavigationThrottle::ThrottleCheckResult ThreatNavigationThrottle::CheckOrWait() {
  if (!navigation_handle()->GetURL().SchemeIsHTTPOrHTTPS() ||
      ThreatListStore::Get()->loaded()) {
    return Check();
  }
  // Lists are still loading (start of the session): wait for them.
  ThreatListStore::Get()->RunWhenLoaded(base::BindOnce(
      &ThreatNavigationThrottle::OnListsLoaded, weak_factory_.GetWeakPtr()));
  return DEFER;
}

void ThreatNavigationThrottle::OnListsLoaded() {
  ThrottleCheckResult result = Check();
  if (result.action() == PROCEED) {
    Resume();
  } else {
    CancelDeferredNavigation(std::move(result));
  }
}

const char* ThreatNavigationThrottle::GetNameForLogging() {
  return "NadhrThreatNavigationThrottle";
}

content::NavigationThrottle::ThrottleCheckResult ThreatNavigationThrottle::Check() {
  content::NavigationHandle* handle = navigation_handle();
  const GURL& url = handle->GetURL();
  if (!url.SchemeIsHTTPOrHTTPS()) {
    return PROCEED;
  }
  const std::string host = url.HostNoBrackets();
  Profile* profile = ProfileFor(*handle);
  if (IsAllowlisted(*profile->GetPrefs(), host)) {
    return PROCEED;
  }
  std::optional<ThreatMatch> match = ThreatListStore::Get()->Match(host);
  if (!match || IsProceededHost(profile, match->host)) {
    return PROCEED;
  }
  if (handle->IsInPrerenderedMainFrame()) {
    return CANCEL;  // Never show anything for an invisible page.
  }
  if (!handle->IsInOutermostMainFrame()) {
    return ThrottleCheckResult(BLOCK_REQUEST, net::ERR_BLOCKED_BY_CLIENT);
  }
  auto page = std::make_unique<ThreatBlockingPage>(
      handle->GetWebContents(), url, std::move(*match),
      profile->GetPrefs()->GetBoolean(prefs::kThreatProtectionProceedAllowed));
  std::string html = page->GetHTMLContents();
  security_interstitials::SecurityInterstitialTabHelper::AssociateBlockingPage(
      handle, std::move(page));
  return ThrottleCheckResult(CANCEL, net::ERR_BLOCKED_BY_CLIENT, std::move(html));
}

}  // namespace nadhr::threat_protection
