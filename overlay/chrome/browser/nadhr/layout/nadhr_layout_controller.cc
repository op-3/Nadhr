// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chrome/browser/nadhr/layout/nadhr_layout_controller.h"

#include "base/feature_list.h"
#include "base/functional/bind.h"
#include "base/notreached.h"
#include "base/task/single_thread_task_runner.h"
#include "chrome/browser/nadhr/nadhr_pref_names.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/layout_constants.h"
#include "chrome/browser/ui/tabs/vertical_tab_strip_state_controller.h"
#include "chrome/common/pref_names.h"
#include "components/bookmarks/common/bookmark_bar_visibility_state.h"
#include "components/bookmarks/common/bookmark_pref_names.h"
#include "components/prefs/pref_service.h"
#include "components/search/ntp_features.h"

namespace nadhr {

namespace {

using bookmarks::BookmarkBarVisibilityState;

// What each layout is made of.
struct LayoutSpec {
  bool vertical_tabs;
  bool tab_rail_collapsed;  // vertical layouts only
  BookmarkBarVisibilityState bookmark_bar;
  bool home_button;
  bool forward_button;
  NadhrDensity density;
};

LayoutSpec SpecFor(Layout layout) {
  switch (layout) {
    case Layout::kClassic:
      // Familiar: tabs on top, bookmarks bar, home button, standard sizes.
      return {false, false, BookmarkBarVisibilityState::kAlwaysShow, true, true,
              NadhrDensity::kStandard};
    case Layout::kDynamic:
      // Tabs on top, slimmer chrome, bookmarks only on the New Tab page.
      return {false, false, BookmarkBarVisibilityState::kOnlyShowOnNtp, false,
              true, NadhrDensity::kDynamic};
    case Layout::kCompact:
      // Tabs on top, smallest chrome, no bookmarks bar.
      return {false, false, BookmarkBarVisibilityState::kAlwaysHide, false,
              true, NadhrDensity::kCompact};
    case Layout::kVertical:
      // Expanded tab sidebar (collapsible), no bookmarks bar.
      return {true, false, BookmarkBarVisibilityState::kAlwaysHide, false,
              true, NadhrDensity::kStandard};
    case Layout::kFocus:
      // Collapsed tab rail; FocusToolbarController hides the toolbar.
      return {true, true, BookmarkBarVisibilityState::kAlwaysHide, false,
              false, NadhrDensity::kStandard};
  }
  NOTREACHED();
}

Layout GetLayout(const PrefService& prefs) {
  const int value = prefs.GetInteger(prefs::kLayout);
  if (value < 0 || value > static_cast<int>(Layout::kMaxValue)) {
    return Layout::kCompact;
  }
  return static_cast<Layout>(value);
}

// PrefService does not notify observers when a value is unchanged, so every
// window may run these writes without causing extra work.
void SetBookmarkBar(PrefService& prefs, BookmarkBarVisibilityState state) {
  if (base::FeatureList::IsEnabled(
          ntp_features::kNtpSimplificationBookmarkBar)) {
    // BookmarkBarController keeps kShowBookmarkBar in sync with this.
    prefs.SetInteger(bookmarks::prefs::kBookmarkBarVisibilityState,
                     static_cast<int>(state));
  } else {
    prefs.SetBoolean(bookmarks::prefs::kShowBookmarkBar,
                     state == BookmarkBarVisibilityState::kAlwaysShow);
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
  // The density is process state, not a pref: restore it for this profile.
  SetNadhrDensity(SpecFor(GetLayout(*prefs_)).density);
  // Writing prefs while the window is being built would make other window
  // features react mid-construction; wait until it is done.
  base::SingleThreadTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce(&LayoutController::ApplyIfNeverApplied,
                                weak_factory_.GetWeakPtr()));
}

LayoutController::~LayoutController() = default;

void LayoutController::ApplyIfNeverApplied() {
  if (prefs_->GetInteger(prefs::kLayoutApplied) !=
      static_cast<int>(GetLayout(*prefs_))) {
    OnLayoutChanged();
  }
}

void LayoutController::OnLayoutChanged() {
  const Layout layout = GetLayout(*prefs_);
  const LayoutSpec spec = SpecFor(layout);

  // Managed (policy) values win over these writes automatically: a user value
  // is stored but the managed one stays in effect.
  prefs_->SetBoolean(::prefs::kVerticalTabsEnabled, spec.vertical_tabs);
  prefs_->SetBoolean(::prefs::kVerticalTabsExpandOnHoverEnabled, true);
  // New windows open with this collapse state.
  prefs_->SetBoolean(::prefs::kVerticalTabsCollapsedState,
                     spec.tab_rail_collapsed);
  SetBookmarkBar(*prefs_, spec.bookmark_bar);
  prefs_->SetBoolean(::prefs::kShowHomeButton, spec.home_button);
  prefs_->SetBoolean(::prefs::kShowForwardButton, spec.forward_button);
  prefs_->SetInteger(prefs::kLayoutApplied, static_cast<int>(layout));
  SetNadhrDensity(spec.density);

  if (spec.vertical_tabs) {
    // The vertical tab strip is swapped in by the controller's own observer of
    // kVerticalTabsEnabled; collapse once that has run.
    base::SingleThreadTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE, base::BindOnce(&LayoutController::ApplyCollapseState,
                                  weak_factory_.GetWeakPtr(),
                                  spec.tab_rail_collapsed));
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
