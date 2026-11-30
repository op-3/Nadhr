// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CHROME_BROWSER_NADHR_THREAT_PROTECTION_THREAT_NAVIGATION_THROTTLE_H_
#define CHROME_BROWSER_NADHR_THREAT_PROTECTION_THREAT_NAVIGATION_THROTTLE_H_

#include "base/memory/weak_ptr.h"
#include "content/public/browser/navigation_throttle.h"

namespace content {
class NavigationThrottleRegistry;
}

namespace nadhr::threat_protection {

// Checks every http(s) navigation and redirect against the installed threat
// lists, before any request is sent. Main frames get a warning page;
// subframes are blocked. The check is an in-memory binary search. Only the
// navigations that start before the lists have loaded (the first moments of
// a session) wait for them, so nothing is let through unchecked.
class ThreatNavigationThrottle : public content::NavigationThrottle {
 public:
  static void MaybeCreateAndAdd(content::NavigationThrottleRegistry& registry);

  explicit ThreatNavigationThrottle(content::NavigationThrottleRegistry& registry);
  ThreatNavigationThrottle(const ThreatNavigationThrottle&) = delete;
  ThreatNavigationThrottle& operator=(const ThreatNavigationThrottle&) = delete;
  ~ThreatNavigationThrottle() override;

  // content::NavigationThrottle:
  ThrottleCheckResult WillStartRequest() override;
  ThrottleCheckResult WillRedirectRequest() override;
  const char* GetNameForLogging() override;

 private:
  ThrottleCheckResult Check();
  ThrottleCheckResult CheckOrWait();
  void OnListsLoaded();

  base::WeakPtrFactory<ThreatNavigationThrottle> weak_factory_{this};
};

}  // namespace nadhr::threat_protection

#endif  // CHROME_BROWSER_NADHR_THREAT_PROTECTION_THREAT_NAVIGATION_THROTTLE_H_
