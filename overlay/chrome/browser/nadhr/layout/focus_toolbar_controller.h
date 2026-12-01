// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CHROME_BROWSER_NADHR_LAYOUT_FOCUS_TOOLBAR_CONTROLLER_H_
#define CHROME_BROWSER_NADHR_LAYOUT_FOCUS_TOOLBAR_CONTROLLER_H_

#include <memory>

#include "base/memory/raw_ptr.h"
#include "base/timer/timer.h"
#include "components/prefs/pref_change_registrar.h"
#include "ui/events/event_observer.h"
#include "ui/views/focus/focus_manager.h"

class BrowserView;

namespace views {
class EventMonitor;
}

namespace nadhr {

// Focus layout: the toolbar (address bar and buttons) is hidden so pages get
// the whole height, and slides back when it is needed:
//   - the pointer reaches the top edge of the window's content area,
//   - anything focuses the address bar (Ctrl+L, Alt+D, F6, typing a search),
//   - keyboard focus moves into the toolbar.
// It hides again shortly after the pointer leaves it and focus is elsewhere.
// Other layouts are unaffected. One per browser window (BrowserView).
class FocusToolbarController : public ui::EventObserver,
                               public views::FocusChangeListener {
 public:
  explicit FocusToolbarController(BrowserView* browser_view);
  FocusToolbarController(const FocusToolbarController&) = delete;
  FocusToolbarController& operator=(const FocusToolbarController&) = delete;
  ~FocusToolbarController() override;

  // Whether BrowserView::IsToolbarVisible() should report the toolbar hidden.
  bool ShouldHideToolbar() const;

  // Shows the toolbar now (e.g. before focusing the address bar).
  void Reveal();

  // ui::EventObserver:
  void OnEvent(const ui::Event& event) override;

  // views::FocusChangeListener:
  void OnDidChangeFocus(views::View* focused_before, views::View* focused_now) override;

 private:
  bool IsFocusLayout() const;
  bool RevealOnHover() const;
  bool ToolbarHasFocus() const;
  void OnLayoutChanged();
  void HideSoon();
  void Hide();
  void Relayout();

  const raw_ptr<BrowserView> browser_view_;
  PrefChangeRegistrar registrar_;
  std::unique_ptr<views::EventMonitor> event_monitor_;
  raw_ptr<views::FocusManager> focus_manager_ = nullptr;
  base::OneShotTimer hide_timer_;
  bool revealed_ = false;
};

}  // namespace nadhr

#endif  // CHROME_BROWSER_NADHR_LAYOUT_FOCUS_TOOLBAR_CONTROLLER_H_
