// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CHROME_BROWSER_NADHR_SCREENSHOT_SCREENSHOT_H_
#define CHROME_BROWSER_NADHR_SCREENSHOT_SCREENSHOT_H_

namespace content {
class WebContents;
}

namespace nadhr::screenshot {

// The page context menu's "Take Screenshot" submenu.
enum class Mode {
  kRegion,    // Drag a rectangle (Chromium's screenshot overlay).
  kElement,   // Hover highlights an element; click captures it.
  kVisible,   // The visible part of the page.
  kFullPage,  // The whole page, scrolled content included.
};

// Starts a screenshot of `web_contents`. Escape cancels while selecting. The
// result opens in a preview with Copy, Download PNG and Cancel.
//
// Nothing runs in the page: selection is drawn by the browser (region) or by
// DevTools' inspect overlay (element), and captures come from the compositor
// or from a browser-side DevTools session (no infobar, no extension).
void Start(content::WebContents* web_contents, Mode mode);

}  // namespace nadhr::screenshot

#endif  // CHROME_BROWSER_NADHR_SCREENSHOT_SCREENSHOT_H_
