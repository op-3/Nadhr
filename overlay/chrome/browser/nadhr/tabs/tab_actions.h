// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CHROME_BROWSER_NADHR_TABS_TAB_ACTIONS_H_
#define CHROME_BROWSER_NADHR_TABS_TAB_ACTIONS_H_

#include <vector>

namespace content {
class WebContents;
}

// Tab context menu actions added by Nadhr (patches/nadhr/tabs/tab-menu.patch).
// The header has no dependencies so TabStripModel can call these without a
// GN dependency on the performance manager (compiled in
// //chrome/browser/ui/webui/nadhr, which is linked into the browser).
namespace nadhr {

// Copies the addresses of `tabs` to the clipboard, one per line, in order.
// Tabs without a committed address are skipped.
void CopyTabUrls(const std::vector<content::WebContents*>& tabs);

// Suspends (discards) `tabs` to free memory; each reloads when selected.
// Goes through Chromium's discard eligibility policy with the Memory Saver
// reason, so protected tabs (visible, playing audio, capturing, with form
// input or user edits, pinned, PiP, DevTools open, ...) are left alone.
void SuspendTabs(const std::vector<content::WebContents*>& tabs);

}  // namespace nadhr

#endif  // CHROME_BROWSER_NADHR_TABS_TAB_ACTIONS_H_
