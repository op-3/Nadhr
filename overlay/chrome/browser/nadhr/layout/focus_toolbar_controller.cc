// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chrome/browser/nadhr/layout/focus_toolbar_controller.h"

#include "base/functional/bind.h"
#include "chrome/browser/nadhr/nadhr_pref_names.h"
#include "chrome/browser/nadhr/nadhr_prefs.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/top_container_view.h"
#include "chrome/browser/ui/views/toolbar/toolbar_view.h"
#include "components/prefs/pref_service.h"
#include "ui/display/screen.h"
#include "ui/events/event.h"
#include "ui/views/event_monitor.h"
#include "ui/views/view.h"
#include "ui/views/widget/widget.h"

namespace nadhr {

namespace {

// Pointer this close to the top of the content area reveals the toolbar.
constexpr int kRevealZone = 6;
// Pointer this far below the toolbar lets it hide.
constexpr int kHideMargin = 24;
constexpr base::TimeDelta kHideDelay = base::Milliseconds(700);

}  // namespace

FocusToolbarController::FocusToolbarController(BrowserView* browser_view)
    : browser_view_(browser_view) {
  registrar_.Init(browser_view_->browser()->GetProfile()->GetPrefs());
  registrar_.Add(prefs::kLayout,
                 base::BindRepeating(&FocusToolbarController::OnLayoutChanged,
                                     base::Unretained(this)));
  registrar_.Add(prefs::kLayoutOptions,
                 base::BindRepeating(&FocusToolbarController::OnLayoutChanged,
                                     base::Unretained(this)));
  views::Widget* widget = browser_view_->GetWidget();
  if (widget) {
    event_monitor_ = views::EventMonitor::CreateWindowMonitor(
        this, widget->GetNativeWindow(),
        {ui::EventType::kMouseMoved, ui::EventType::kMouseDragged,
         ui::EventType::kMouseExited});
    focus_manager_ = widget->GetFocusManager();
    if (focus_manager_) {
      focus_manager_->AddFocusChangeListener(this);
    }
  }
}

FocusToolbarController::~FocusToolbarController() {
  if (focus_manager_) {
    focus_manager_->RemoveFocusChangeListener(this);
  }
}

bool FocusToolbarController::IsFocusLayout() const {
  const PrefService& prefs = *browser_view_->browser()->GetProfile()->GetPrefs();
  // "Keep the toolbar visible" (auto_hide off) turns the hiding off; address
  // bar and keyboard focus always reveal it, for accessibility.
  return prefs.GetInteger(prefs::kLayout) == static_cast<int>(Layout::kFocus) &&
         GetLayoutBool(prefs, Layout::kFocus, "auto_hide", true);
}

bool FocusToolbarController::RevealOnHover() const {
  return GetLayoutBool(*browser_view_->browser()->GetProfile()->GetPrefs(),
                       Layout::kFocus, "reveal_on_hover", true);
}

bool FocusToolbarController::ShouldHideToolbar() const {
  return IsFocusLayout() && !revealed_;
}

bool FocusToolbarController::ToolbarHasFocus() const {
  const views::View* focused = focus_manager_ ? focus_manager_->GetFocusedView() : nullptr;
  return focused && browser_view_->toolbar() && browser_view_->toolbar()->Contains(focused);
}

void FocusToolbarController::Reveal() {
  hide_timer_.Stop();
  if (!revealed_ && IsFocusLayout()) {
    revealed_ = true;
    Relayout();
  }
}

void FocusToolbarController::HideSoon() {
  if (revealed_ && !hide_timer_.IsRunning()) {
    hide_timer_.Start(FROM_HERE, kHideDelay,
                      base::BindOnce(&FocusToolbarController::Hide, base::Unretained(this)));
  }
}

void FocusToolbarController::Hide() {
  if (revealed_ && !ToolbarHasFocus()) {
    revealed_ = false;
    Relayout();
  }
}

void FocusToolbarController::Relayout() {
  browser_view_->InvalidateLayout();
}

void FocusToolbarController::OnLayoutChanged() {
  hide_timer_.Stop();
  revealed_ = false;
  Relayout();
}

void FocusToolbarController::OnEvent(const ui::Event& event) {
  if (!IsFocusLayout() || !browser_view_->top_container()) {
    return;
  }
  gfx::Point point = display::Screen::Get()->GetCursorScreenPoint();
  views::View::ConvertPointFromScreen(browser_view_, &point);
  const gfx::Rect top = browser_view_->top_container()->bounds();
  if (event.type() == ui::EventType::kMouseExited) {
    HideSoon();
    return;
  }
  if (!revealed_) {
    if (!RevealOnHover()) {
      return;
    }
    // The content area starts where the (hidden) toolbar would be.
    if (point.y() >= top.y() - kRevealZone && point.y() <= top.y() + kRevealZone &&
        point.x() >= 0 && point.x() <= browser_view_->width()) {
      Reveal();
    }
    return;
  }
  if (point.y() > top.bottom() + kHideMargin && !ToolbarHasFocus()) {
    HideSoon();
  } else {
    hide_timer_.Stop();
  }
}

void FocusToolbarController::OnDidChangeFocus(views::View* focused_before,
                                              views::View* focused_now) {
  if (!IsFocusLayout() || !browser_view_->toolbar()) {
    return;
  }
  if (focused_now && browser_view_->toolbar()->Contains(focused_now)) {
    Reveal();
  } else if (revealed_) {
    HideSoon();
  }
}

}  // namespace nadhr
