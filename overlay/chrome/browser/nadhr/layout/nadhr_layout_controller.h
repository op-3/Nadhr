// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CHROME_BROWSER_NADHR_LAYOUT_NADHR_LAYOUT_CONTROLLER_H_
#define CHROME_BROWSER_NADHR_LAYOUT_NADHR_LAYOUT_CONTROLLER_H_

#include "base/memory/raw_ptr.h"
#include "base/memory/raw_ref.h"
#include "base/memory/weak_ptr.h"
#include "components/prefs/pref_change_registrar.h"

class BrowserWindowInterface;
class PrefService;

namespace nadhr {

// Applies the Nadhr layout preset (prefs::kLayout) to one browser window.
//
// A layout is a combination of settings Chromium already applies live to
// every open window (vertical tabs, bookmark bar, toolbar buttons), the
// window's tab rail collapse state, and the browser chrome density (tab strip,
// toolbar and address bar heights; SetNadhrDensity()). When the preset
// changes, this writes those settings; the existing controllers then update
// the window in place, so tabs, sessions and navigation state are untouched
// and only one tab strip view exists at a time.
//
// Each layout's Customize Layout options (prefs::kLayoutOptions) adjust its
// defaults; changing them re-applies the current layout.
//
// The Chromium prefs are written when the preset changes, and once for a
// profile that has never had its preset applied (a new profile gets the
// default, Compact). Later launches only restore the density, so a user's
// adjustments of the individual settings are kept.
class LayoutController {
 public:
  LayoutController(BrowserWindowInterface& browser, PrefService* prefs);
  LayoutController(const LayoutController&) = delete;
  LayoutController& operator=(const LayoutController&) = delete;
  ~LayoutController();

 private:
  void ApplyIfNeverApplied();
  void OnLayoutChanged();
  void ApplyCollapseState(bool collapsed, int width);

  const raw_ref<BrowserWindowInterface> browser_;
  const raw_ptr<PrefService> prefs_;
  PrefChangeRegistrar registrar_;
  base::WeakPtrFactory<LayoutController> weak_factory_{this};
};

}  // namespace nadhr

#endif  // CHROME_BROWSER_NADHR_LAYOUT_NADHR_LAYOUT_CONTROLLER_H_
