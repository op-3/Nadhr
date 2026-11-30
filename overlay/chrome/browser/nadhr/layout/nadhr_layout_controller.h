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
// every open window (vertical tabs, bookmark bar, toolbar buttons) plus the
// window's tab rail collapse state. When the preset changes, this writes
// those settings; the existing controllers then update the window in place,
// so tabs, sessions and navigation state are untouched and only one tab strip
// view exists at a time. Nothing is written at startup, so a user's later
// adjustments of the individual settings are kept.
class LayoutController {
 public:
  LayoutController(BrowserWindowInterface& browser, PrefService* prefs);
  LayoutController(const LayoutController&) = delete;
  LayoutController& operator=(const LayoutController&) = delete;
  ~LayoutController();

 private:
  void OnLayoutChanged();
  void ApplyCollapseState(bool collapsed);

  const raw_ref<BrowserWindowInterface> browser_;
  const raw_ptr<PrefService> prefs_;
  PrefChangeRegistrar registrar_;
  base::WeakPtrFactory<LayoutController> weak_factory_{this};
};

}  // namespace nadhr

#endif  // CHROME_BROWSER_NADHR_LAYOUT_NADHR_LAYOUT_CONTROLLER_H_
