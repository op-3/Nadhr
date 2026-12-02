// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CHROME_BROWSER_NADHR_QUICK_SWITCHER_QUICK_SWITCHER_H_
#define CHROME_BROWSER_NADHR_QUICK_SWITCHER_QUICK_SWITCHER_H_

class BrowserWindowInterface;

namespace nadhr {

// Opens the Quick Switcher (Ctrl+K, IDC_NADHR_QUICK_SWITCHER) over `browser`:
// one search field over browser commands, open tabs, tab groups, bookmarks
// and history. Native Views (no WebUI, no extra renderer process); history
// is queried on demand, bounded, and never leaves the device.
// Implemented in quick_switcher_view.cc (//chrome/browser/ui/views/frame).
void ShowQuickSwitcher(BrowserWindowInterface* browser);

}  // namespace nadhr

#endif  // CHROME_BROWSER_NADHR_QUICK_SWITCHER_QUICK_SWITCHER_H_
