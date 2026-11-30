// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chrome/browser/nadhr/layout/nadhr_layout_controller.h"

#include <algorithm>

#include "base/feature_list.h"
#include "base/functional/bind.h"
#include "base/task/single_thread_task_runner.h"
#include "chrome/browser/nadhr/nadhr_pref_names.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/tabs/vertical_tab_strip_state_controller.h"
#include "chrome/common/pref_names.h"
#include "components/bookmarks/common/bookmark_bar_visibility_state.h"
#include "components/bookmarks/common/bookmark_pref_names.h"
#include "components/prefs/pref_service.h"
#include "components/search/ntp_features.h"

namespace nadhr {

namespace {

Layout GetLayout(const PrefService& prefs) {
  const int value = prefs.GetInteger(prefs::kLayout);
  return static_cast<Layout>(
      std::clamp(value, 0, static_cast<int>(Layout::kMaxValue)));
}

// PrefService does not notify observers when a value is unchanged, so every
// window may run these writes without causing extra work.
void SetBookmarkBarShown(PrefService& prefs, bool shown) {
  if (base::FeatureList::IsEnabled(
          ntp_features::kNtpSimplificationBookmarkBar)) {
    // BookmarkBarController keeps kShowBookmarkBar in sync with this.
    prefs.SetInteger(
        bookmarks::prefs::kBookmarkBarVisibilityState,
        static_cast<int>(shown
                             ? bookmarks::BookmarkBarVisibilityState::kAlwaysShow
                             : bookmarks::BookmarkBarVisibilityState::kAlwaysHide));
  } else {
    prefs.SetBoolean(bookmarks::prefs::kShowBookmarkBar, shown);
  }
}

}  // namespace

LayoutController::LayoutController(BrowserWindowInterface& browser,
                                   PrefService* prefs)
    : browser_(browser), prefs_(prefs) {
  registrar_.Init(prefs_);
  registrar_.Add(prefs::kLayout,
                 base::BindRepeating(&LayoutController::OnLayoutChanged,
                                     base::Unretained(this)));
}

LayoutController::~LayoutController() = default;

void LayoutController::OnLayoutChanged() {
  const Layout layout = GetLayout(*prefs_);
  const bool classic = layout == Layout::kClassic;
  const bool focus = layout == Layout::kFocus;

  // Managed (policy) values win over these writes automatically: a user value
  // is stored but the managed one stays in effect.
  prefs_->SetBoolean(::prefs::kVerticalTabsEnabled, !classic);
  prefs_->SetBoolean(::prefs::kVerticalTabsExpandOnHoverEnabled, true);
  // New windows open with this collapse state.
  prefs_->SetBoolean(::prefs::kVerticalTabsCollapsedState, focus);
  SetBookmarkBarShown(*prefs_, classic);
  prefs_->SetBoolean(::prefs::kShowHomeButton, classic);
  prefs_->SetBoolean(::prefs::kShowForwardButton, !focus);

  if (!classic) {
    // The vertical tab strip is swapped in by the controller's own observer of
    // kVerticalTabsEnabled; collapse once that has run.
    base::SingleThreadTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE, base::BindOnce(&LayoutController::ApplyCollapseState,
                                  weak_factory_.GetWeakPtr(), focus));
  }
}

void LayoutController::ApplyCollapseState(bool collapsed) {
  auto* vertical_tabs =
      tabs::VerticalTabStripStateController::From(&browser_.get());
  if (vertical_tabs && vertical_tabs->ShouldDisplayVerticalTabs() &&
      vertical_tabs->IsCollapsed() != collapsed) {
    vertical_tabs->RequestCollapse(collapsed);
  }
}

}  // namespace nadhr
