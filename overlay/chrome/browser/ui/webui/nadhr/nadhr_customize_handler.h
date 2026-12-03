// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CHROME_BROWSER_UI_WEBUI_NADHR_NADHR_CUSTOMIZE_HANDLER_H_
#define CHROME_BROWSER_UI_WEBUI_NADHR_NADHR_CUSTOMIZE_HANDLER_H_

#include <optional>
#include <string>

#include "base/values.h"
#include "components/prefs/pref_change_registrar.h"
#include "content/public/browser/web_ui_message_handler.h"
#include "third_party/skia/include/core/SkColor.h"

class Profile;

namespace nadhr {

// Backend of the Customize Nadhr panel (shared/customize_panel.js), added to
// Settings (chrome://settings) and the New Tab page. Everything it changes is
// an existing setting, applied live by its owner:
//   - mode and colors: ThemeService (browser.theme.*), so the browser frame,
//     toolbar and WebUI pages follow; Nadhr only records which theme card is
//     selected and the user's saved custom themes;
//   - layout and per-layout options: nadhr.layout / nadhr.layout_options,
//     applied by nadhr::LayoutController and FocusToolbarController;
//   - toolbar buttons: PinnedToolbarActionsModel and the toolbar prefs;
//   - New Tab shortcuts: nadhr.ntp.*.
// Every value from the page is validated here; policy-managed settings are
// reported as managed and never written.
class CustomizeHandler : public content::WebUIMessageHandler {
 public:
  CustomizeHandler();
  CustomizeHandler(const CustomizeHandler&) = delete;
  CustomizeHandler& operator=(const CustomizeHandler&) = delete;
  ~CustomizeHandler() override;

  // Parses "#rrggbb" (exactly). Exposed for tests.
  static std::optional<SkColor> ParseColor(const std::string& text);

  // content::WebUIMessageHandler:
  void RegisterMessages() override;
  void OnJavascriptAllowed() override;
  void OnJavascriptDisallowed() override;

 private:
  Profile* profile();
  base::DictValue BuildState();
  void SendState();

  void HandleGetState(const base::ListValue& args);
  void HandleSetColorScheme(const base::ListValue& args);
  void HandleApplyTheme(const base::ListValue& args);
  void HandleSaveCustomTheme(const base::ListValue& args);
  void HandleDeleteCustomTheme(const base::ListValue& args);
  void HandleSetFollowDeviceColors(const base::ListValue& args);
  void HandleSetLayout(const base::ListValue& args);
  void HandleSetLayoutOption(const base::ListValue& args);
  void HandleResetLayout(const base::ListValue& args);
  void HandleSetToolbarItem(const base::ListValue& args);
  void HandleSetShortcutsVisible(const base::ListValue& args);
  void HandleSetShortcutsMode(const base::ListValue& args);
  void HandleSetShortcuts(const base::ListValue& args);
  void HandleResetAll(const base::ListValue& args);
  void HandleSetAutoPip(const base::ListValue& args);

  void ResetAppearance();

  PrefChangeRegistrar registrar_;
};

}  // namespace nadhr

#endif  // CHROME_BROWSER_UI_WEBUI_NADHR_NADHR_CUSTOMIZE_HANDLER_H_
