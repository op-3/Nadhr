// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chrome/browser/ui/webui/nadhr/nadhr_customize_handler.h"

#include <array>
#include <string_view>
#include <utility>

#include "base/functional/bind.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/string_util.h"
#include "base/strings/stringprintf.h"
#include "base/strings/utf_string_conversions.h"
#include "build/build_config.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/nadhr/nadhr_pref_names.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/themes/theme_service.h"
#include "chrome/browser/themes/theme_service_factory.h"
#include "chrome/browser/ui/actions/chrome_action_id.h"
#include "chrome/browser/ui/toolbar/pinned_toolbar/pinned_toolbar_actions_model.h"
#include "chrome/browser/ui/toolbar/toolbar_pref_names.h"
#include "chrome/browser/ui/webui/nadhr/nadhr_webui_strings.h"
#include "chrome/common/pref_names.h"
#include "components/prefs/pref_service.h"
#include "components/prefs/scoped_user_pref_update.h"
#include "components/webui/flags/flags_ui_pref_names.h"
#include "content/public/browser/web_ui.h"
#include "ui/base/l10n/l10n_util.h"
#include "url/gurl.h"

namespace nadhr {

namespace {

// Nadhr Indigo, the default theme (also the default of browser.theme.user_color2,
// patches/nadhr/theme/default-theme.patch).
constexpr SkColor kDefaultColor = SkColorSetRGB(0x5B, 0x5F, 0xC7);
constexpr ui::mojom::BrowserColorVariant kDefaultVariant =
    ui::mojom::BrowserColorVariant::kTonalSpot;

constexpr size_t kMaxCustomThemes = 24;
constexpr size_t kMaxThemeName = 40;     // UTF-16 code units
constexpr size_t kMaxShortcuts = 12;
constexpr size_t kMaxShortcutTitle = 100;
constexpr size_t kMaxUrlLength = 2048;

// chrome://flags entry for Chromium's automatic picture-in-picture of any
// playing video when the user switches away (off by default; "@1" is its
// Enabled option). Features are fixed at startup: applies after a restart.
constexpr char kAutoPipFlag[] = "browser-initiated-automatic-picture-in-picture@1";

bool AutoPipEnabled() {
  for (const base::Value& entry :
       g_browser_process->local_state()->GetList(flags_ui::prefs::kAboutFlagsEntries)) {
    if (entry.is_string() && entry.GetString() == kAutoPipFlag) {
      return true;
    }
  }
  return false;
}

// Toolbar buttons that are pinned actions (PinnedToolbarActionsModel).
struct PinnedItem {
  const char* id;
  actions::ActionId action;
};
constexpr auto kPinnedItems = std::to_array<PinnedItem>({
    {"downloads", kActionShowDownloads},
    {"bookmarks", kActionSidePanelShowBookmarks},
    {"readingList", kActionSidePanelShowReadingList},
    {"taskManager", kActionTaskManager},
    {"print", kActionPrint},
    {"copyLink", kActionCopyUrl},
});

// Toolbar buttons that are their own boolean pref.
struct PrefItem {
  const char* id;
  const char* pref;
  bool default_value;
};
constexpr auto kPrefItems = std::to_array<PrefItem>({
    {"tabSearch", ::prefs::kTabSearchPinnedToTabstrip, true},
    {"splitView", ::prefs::kPinSplitTabButton, false},
});

// Customize Layout options: which layouts accept a key, and its values
// (empty = boolean). Mirrors nadhr_prefs.h and LayoutController.
struct LayoutOptionSpec {
  const char* key;
  std::array<bool, 5> layouts;  // indexed by nadhr::Layout value
  std::array<const char*, 3> values;
};
// Layout values: 0 Classic, 1 Vertical, 2 Focus, 3 Dynamic, 4 Compact.
constexpr auto kLayoutOptionSpecs = std::to_array<LayoutOptionSpec>({
    {"density", {true, false, false, true, true}, {"compact", "comfortable", nullptr}},
    {"bookmarks", {true, false, false, true, true}, {"always", "ntp", "hidden"}},
    {"home", {true, true, true, true, true}, {nullptr, nullptr, nullptr}},
    {"forward", {true, true, true, true, true}, {nullptr, nullptr, nullptr}},
    {"width", {false, true, false, false, false}, {"narrow", "normal", "wide"}},
    {"auto_collapse", {false, true, false, false, false}, {nullptr, nullptr, nullptr}},
    {"auto_hide", {false, false, true, false, false}, {nullptr, nullptr, nullptr}},
    {"reveal_on_hover", {false, false, true, false, false}, {nullptr, nullptr, nullptr}},
});

bool IsValidOption(int layout, const std::string& key, const base::Value& value) {
  for (const LayoutOptionSpec& spec : kLayoutOptionSpecs) {
    if (key != spec.key || !spec.layouts[static_cast<size_t>(layout)]) {
      continue;
    }
    if (!spec.values[0]) {
      return value.is_bool();
    }
    if (!value.is_string()) {
      return false;
    }
    for (const char* allowed : spec.values) {
      if (allowed && value.GetString() == allowed) {
        return true;
      }
    }
  }
  return false;
}

std::string ColorToString(SkColor color) {
  return base::StringPrintf("#%02x%02x%02x", SkColorGetR(color), SkColorGetG(color),
                            SkColorGetB(color));
}

std::optional<int> IntArg(const base::ListValue& args, size_t index, int min, int max) {
  if (index >= args.size() || !args[index].is_int()) {
    return std::nullopt;
  }
  const int value = args[index].GetInt();
  if (value < min || value > max) {
    return std::nullopt;
  }
  return value;
}

std::optional<bool> BoolArg(const base::ListValue& args, size_t index) {
  if (index >= args.size() || !args[index].is_bool()) {
    return std::nullopt;
  }
  return args[index].GetBool();
}

const std::string* StringArg(const base::ListValue& args, size_t index) {
  return index < args.size() && args[index].is_string() ? &args[index].GetString()
                                                        : nullptr;
}

// Theme card ids: preset ids and "custom:<n>", lowercase letters, digits, ':'.
bool IsValidSelection(const std::string& selection) {
  if (selection.empty() || selection.size() > 32) {
    return false;
  }
  for (char c : selection) {
    if (!base::IsAsciiLower(c) && !base::IsAsciiDigit(c) && c != ':') {
      return false;
    }
  }
  return true;
}

}  // namespace

CustomizeHandler::CustomizeHandler() = default;
CustomizeHandler::~CustomizeHandler() = default;

// static
std::optional<SkColor> CustomizeHandler::ParseColor(const std::string& text) {
  if (text.size() != 7 || text[0] != '#') {
    return std::nullopt;
  }
  for (size_t i = 1; i < text.size(); ++i) {
    if (!base::IsHexDigit(text[i])) {
      return std::nullopt;
    }
  }
  uint32_t rgb = 0;
  if (!base::HexStringToUInt(std::string_view(text).substr(1), &rgb)) {
    return std::nullopt;
  }
  return SkColorSetRGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
}

Profile* CustomizeHandler::profile() {
  return Profile::FromWebUI(web_ui());
}

void CustomizeHandler::RegisterMessages() {
  using Method = void (CustomizeHandler::*)(const base::ListValue&);
  static constexpr struct {
    const char* name;
    Method method;
  } kMessages[] = {
      {"getCustomizeState", &CustomizeHandler::HandleGetState},
      {"customizeSetColorScheme", &CustomizeHandler::HandleSetColorScheme},
      {"customizeApplyTheme", &CustomizeHandler::HandleApplyTheme},
      {"customizeSaveCustomTheme", &CustomizeHandler::HandleSaveCustomTheme},
      {"customizeDeleteCustomTheme", &CustomizeHandler::HandleDeleteCustomTheme},
      {"customizeSetFollowDeviceColors", &CustomizeHandler::HandleSetFollowDeviceColors},
      {"customizeSetLayout", &CustomizeHandler::HandleSetLayout},
      {"customizeSetLayoutOption", &CustomizeHandler::HandleSetLayoutOption},
      {"customizeResetLayout", &CustomizeHandler::HandleResetLayout},
      {"customizeSetToolbarItem", &CustomizeHandler::HandleSetToolbarItem},
      {"customizeSetShortcutsVisible", &CustomizeHandler::HandleSetShortcutsVisible},
      {"customizeSetShortcutsMode", &CustomizeHandler::HandleSetShortcutsMode},
      {"customizeSetShortcuts", &CustomizeHandler::HandleSetShortcuts},
      {"customizeResetAll", &CustomizeHandler::HandleResetAll},
      {"customizeSetAutoPip", &CustomizeHandler::HandleSetAutoPip},
  };
  for (const auto& message : kMessages) {
    web_ui()->RegisterMessageCallback(
        message.name, base::BindRepeating(message.method, base::Unretained(this)));
  }
}

void CustomizeHandler::OnJavascriptAllowed() {
  // Any change, from this panel, another window or Settings, is pushed to the
  // page so every open panel and the New Tab page stay current.
  registrar_.Init(profile()->GetPrefs());
  const base::RepeatingClosure send = base::BindRepeating(
      &CustomizeHandler::SendState, base::Unretained(this));
  for (const char* pref :
       {::prefs::kBrowserColorScheme, ::prefs::kUserColor, ::prefs::kBrowserColorVariant,
        ::prefs::kGrayscaleThemeEnabled, ::prefs::kBrowserFollowsSystemThemeColors,
        ::prefs::kShowHomeButton, ::prefs::kShowForwardButton, ::prefs::kPinnedActions,
        ::prefs::kTabSearchPinnedToTabstrip, ::prefs::kPinSplitTabButton, prefs::kLayout,
        prefs::kLayoutOptions, prefs::kThemeSelection, prefs::kCustomThemes,
        prefs::kNtpShortcutsVisible, prefs::kNtpShortcutsMode, prefs::kNtpShortcuts}) {
    registrar_.Add(pref, send);
  }
}

void CustomizeHandler::OnJavascriptDisallowed() {
  registrar_.Reset();
}

void CustomizeHandler::SendState() {
  FireWebUIListener("customize-state-changed", BuildState());
}

base::DictValue CustomizeHandler::BuildState() {
  PrefService* prefs = profile()->GetPrefs();
  ThemeService* theme = ThemeServiceFactory::GetForProfile(profile());

  base::DictValue strings;
  for (const webui::LocalizedString& s : kCustomizeStrings) {
    strings.Set(s.name, l10n_util::GetStringUTF16(s.id));
  }

  const std::optional<SkColor> user_color = theme->GetUserColor();
#if BUILDFLAG(IS_WIN)
  constexpr bool kFollowDeviceSupported = true;
#else
  constexpr bool kFollowDeviceSupported = false;
#endif

  base::DictValue toolbar;
  base::DictValue toolbar_managed;
  toolbar.Set("home", prefs->GetBoolean(::prefs::kShowHomeButton));
  toolbar.Set("forward", prefs->GetBoolean(::prefs::kShowForwardButton));
  toolbar_managed.Set("home", prefs->IsManagedPreference(::prefs::kShowHomeButton));
  toolbar_managed.Set("forward", prefs->IsManagedPreference(::prefs::kShowForwardButton));
  PinnedToolbarActionsModel* model = PinnedToolbarActionsModel::Get(profile());
  for (const PinnedItem& item : kPinnedItems) {
    toolbar.Set(item.id, model && model->Contains(item.action));
    toolbar_managed.Set(item.id, prefs->IsManagedPreference(::prefs::kPinnedActions));
  }
  for (const PrefItem& item : kPrefItems) {
    toolbar.Set(item.id, prefs->GetBoolean(item.pref));
    toolbar_managed.Set(item.id, prefs->IsManagedPreference(item.pref));
  }

  return base::DictValue()
      .Set("strings", std::move(strings))
      .Set("colorScheme", prefs->GetInteger(::prefs::kBrowserColorScheme))
      .Set("colorSchemeManaged", prefs->IsManagedPreference(::prefs::kBrowserColorScheme))
      .Set("selection", prefs->GetString(prefs::kThemeSelection))
      .Set("userColor", user_color ? ColorToString(*user_color) : std::string())
      .Set("variant", static_cast<int>(theme->GetBrowserColorVariant()))
      .Set("grayscale", theme->GetIsGrayscale())
      .Set("policyColor", theme->UsingPolicyTheme())
      .Set("followDevice", theme->UsingDeviceTheme())
      .Set("followDeviceSupported", kFollowDeviceSupported)
      .Set("customThemes", prefs->GetList(prefs::kCustomThemes).Clone())
      .Set("layout", prefs->GetInteger(prefs::kLayout))
      .Set("layoutManaged", prefs->IsManagedPreference(prefs::kLayout))
      .Set("layoutOptions", prefs->GetDict(prefs::kLayoutOptions).Clone())
      .Set("toolbar", std::move(toolbar))
      .Set("toolbarManaged", std::move(toolbar_managed))
      .Set("shortcutsVisible", prefs->GetBoolean(prefs::kNtpShortcutsVisible))
      .Set("shortcutsMode", prefs->GetInteger(prefs::kNtpShortcutsMode))
      .Set("shortcuts", prefs->GetList(prefs::kNtpShortcuts).Clone())
      .Set("autoPip", AutoPipEnabled());
}

void CustomizeHandler::HandleGetState(const base::ListValue& args) {
  if (args.empty()) {
    return;
  }
  AllowJavascript();
  ResolveJavascriptCallback(args[0], BuildState());
}

void CustomizeHandler::HandleSetColorScheme(const base::ListValue& args) {
  const std::optional<int> scheme =
      IntArg(args, 0, 0, static_cast<int>(ThemeService::BrowserColorScheme::kDark));
  if (!scheme || profile()->GetPrefs()->IsManagedPreference(::prefs::kBrowserColorScheme)) {
    return;
  }
  ThemeServiceFactory::GetForProfile(profile())->SetBrowserColorScheme(
      static_cast<ThemeService::BrowserColorScheme>(*scheme));
}

// args: [selection, "#rrggbb", variant 1-4, grayscale]
void CustomizeHandler::HandleApplyTheme(const base::ListValue& args) {
  ThemeService* theme = ThemeServiceFactory::GetForProfile(profile());
  const std::string* selection = StringArg(args, 0);
  const std::string* seed = StringArg(args, 1);
  const std::optional<int> variant = IntArg(
      args, 2, static_cast<int>(ui::mojom::BrowserColorVariant::kTonalSpot),
      static_cast<int>(ui::mojom::BrowserColorVariant::kExpressive));
  const std::optional<bool> grayscale = BoolArg(args, 3);
  if (!selection || !IsValidSelection(*selection) || !seed || !variant || !grayscale ||
      theme->UsingPolicyTheme()) {
    return;
  }
  const std::optional<SkColor> color = ParseColor(*seed);
  if (!color) {
    return;
  }
  // Picking a theme is an explicit choice: stop following the device colors.
  theme->UseDeviceTheme(false);
  if (*grayscale) {
    theme->SetIsGrayscale(true);
  } else {
    theme->SetIsGrayscale(false);
    theme->SetUserColorAndBrowserColorVariant(
        *color, static_cast<ui::mojom::BrowserColorVariant>(*variant));
  }
  profile()->GetPrefs()->SetString(prefs::kThemeSelection, *selection);
}

// args: [callback id, {id?, name, primary, secondary, variant}]
// Resolves {id} or {error: "name" | "color" | "full"}.
void CustomizeHandler::HandleSaveCustomTheme(const base::ListValue& args) {
  if (args.size() < 2 || !args[1].is_dict()) {
    return;
  }
  AllowJavascript();
  const base::DictValue& input = args[1].GetDict();
  const std::string* name = input.FindString("name");
  const std::string* primary = input.FindString("primary");
  const std::string* secondary = input.FindString("secondary");
  const std::optional<int> variant = input.FindInt("variant");
  const std::string* id = input.FindString("id");

  std::u16string trimmed;
  if (name) {
    base::TrimWhitespace(base::UTF8ToUTF16(*name), base::TRIM_ALL, &trimmed);
  }
  if (trimmed.empty() || trimmed.size() > kMaxThemeName) {
    ResolveJavascriptCallback(args[0], base::DictValue().Set("error", "name"));
    return;
  }
  const bool secondary_ok = !secondary || secondary->empty() || ParseColor(*secondary);
  const bool variant_ok =
      variant &&
      *variant >= static_cast<int>(ui::mojom::BrowserColorVariant::kTonalSpot) &&
      *variant <= static_cast<int>(ui::mojom::BrowserColorVariant::kExpressive);
  if (!primary || !ParseColor(*primary) || !secondary_ok || !variant_ok) {
    ResolveJavascriptCallback(args[0], base::DictValue().Set("error", "color"));
    return;
  }

  ScopedListPrefUpdate update(profile()->GetPrefs(), prefs::kCustomThemes);
  base::ListValue& themes = update.Get();
  base::DictValue* existing = nullptr;
  int next_id = 1;
  for (base::Value& entry : themes) {
    if (!entry.is_dict()) {
      continue;
    }
    const std::string* entry_id = entry.GetDict().FindString("id");
    int number = 0;
    if (entry_id && base::StringToInt(*entry_id, &number) && number >= next_id) {
      next_id = number + 1;
    }
    if (id && entry_id && *entry_id == *id) {
      existing = &entry.GetDict();
    }
  }
  if (!existing && themes.size() >= kMaxCustomThemes) {
    ResolveJavascriptCallback(args[0], base::DictValue().Set("error", "full"));
    return;
  }
  base::DictValue theme;
  const std::string theme_id = existing ? *existing->FindString("id")
                                        : base::NumberToString(next_id);
  theme.Set("id", theme_id);
  theme.Set("name", trimmed);
  theme.Set("primary", base::ToLowerASCII(*primary));
  theme.Set("secondary", secondary ? base::ToLowerASCII(*secondary) : std::string());
  theme.Set("variant", *variant);
  if (existing) {
    *existing = std::move(theme);
  } else {
    themes.Append(std::move(theme));
  }
  ResolveJavascriptCallback(args[0], base::DictValue().Set("id", theme_id));
}

void CustomizeHandler::HandleDeleteCustomTheme(const base::ListValue& args) {
  const std::string* id = StringArg(args, 0);
  if (!id) {
    return;
  }
  PrefService* prefs = profile()->GetPrefs();
  ScopedListPrefUpdate(prefs, prefs::kCustomThemes)->EraseIf([&](const base::Value& v) {
    return v.is_dict() && v.GetDict().FindString("id") &&
           *v.GetDict().FindString("id") == *id;
  });
  if (prefs->GetString(prefs::kThemeSelection) == "custom:" + *id) {
    ResetAppearance();
  }
}

void CustomizeHandler::HandleSetFollowDeviceColors(const base::ListValue& args) {
#if BUILDFLAG(IS_WIN)
  const std::optional<bool> follow = BoolArg(args, 0);
  ThemeService* theme = ThemeServiceFactory::GetForProfile(profile());
  if (follow && !theme->UsingPolicyTheme()) {
    theme->UseDeviceTheme(*follow);
  }
#endif
}

void CustomizeHandler::HandleSetLayout(const base::ListValue& args) {
  const std::optional<int> layout =
      IntArg(args, 0, 0, static_cast<int>(Layout::kMaxValue));
  PrefService* prefs = profile()->GetPrefs();
  if (layout && !prefs->IsManagedPreference(prefs::kLayout)) {
    prefs->SetInteger(prefs::kLayout, *layout);
  }
}

// args: [layout, key, value]
void CustomizeHandler::HandleSetLayoutOption(const base::ListValue& args) {
  const std::optional<int> layout =
      IntArg(args, 0, 0, static_cast<int>(Layout::kMaxValue));
  const std::string* key = StringArg(args, 1);
  if (!layout || !key || args.size() < 3 || !IsValidOption(*layout, *key, args[2])) {
    return;
  }
  ScopedDictPrefUpdate update(profile()->GetPrefs(), prefs::kLayoutOptions);
  update->EnsureDict(base::NumberToString(*layout))->Set(*key, args[2].Clone());
}

void CustomizeHandler::HandleResetLayout(const base::ListValue& args) {
  const std::optional<int> layout =
      IntArg(args, 0, 0, static_cast<int>(Layout::kMaxValue));
  if (layout) {
    ScopedDictPrefUpdate(profile()->GetPrefs(), prefs::kLayoutOptions)
        ->Remove(base::NumberToString(*layout));
  }
}

// args: [item id, shown]
void CustomizeHandler::HandleSetToolbarItem(const base::ListValue& args) {
  const std::string* id = StringArg(args, 0);
  const std::optional<bool> shown = BoolArg(args, 1);
  if (!id || !shown) {
    return;
  }
  PrefService* prefs = profile()->GetPrefs();
  if (*id == "home" || *id == "forward") {
    // Stored with the current layout, so each layout keeps its own buttons;
    // LayoutController writes browser.show_*_button.
    const char* pref = *id == "home" ? ::prefs::kShowHomeButton : ::prefs::kShowForwardButton;
    if (!prefs->IsManagedPreference(pref)) {
      ScopedDictPrefUpdate update(prefs, prefs::kLayoutOptions);
      update->EnsureDict(base::NumberToString(prefs->GetInteger(prefs::kLayout)))
          ->Set(*id, *shown);
    }
    return;
  }
  for (const PinnedItem& item : kPinnedItems) {
    if (*id == item.id) {
      PinnedToolbarActionsModel* model = PinnedToolbarActionsModel::Get(profile());
      if (model && model->CanUpdate() &&
          !prefs->IsManagedPreference(::prefs::kPinnedActions)) {
        model->UpdatePinnedState(item.action, *shown);
      }
      return;
    }
  }
  for (const PrefItem& item : kPrefItems) {
    if (*id == item.id && !prefs->IsManagedPreference(item.pref)) {
      prefs->SetBoolean(item.pref, *shown);
      return;
    }
  }
}

void CustomizeHandler::HandleSetShortcutsVisible(const base::ListValue& args) {
  if (const std::optional<bool> visible = BoolArg(args, 0)) {
    profile()->GetPrefs()->SetBoolean(prefs::kNtpShortcutsVisible, *visible);
  }
}

void CustomizeHandler::HandleSetShortcutsMode(const base::ListValue& args) {
  if (const std::optional<int> mode =
          IntArg(args, 0, 0, static_cast<int>(ShortcutsMode::kMaxValue))) {
    profile()->GetPrefs()->SetInteger(prefs::kNtpShortcutsMode, *mode);
  }
}

// args: [[{url, title}, ...]]: the whole list, in order (add, edit, remove,
// reorder). Rejected entirely if any entry is invalid.
void CustomizeHandler::HandleSetShortcuts(const base::ListValue& args) {
  if (args.empty() || !args[0].is_list() || args[0].GetList().size() > kMaxShortcuts) {
    return;
  }
  base::ListValue shortcuts;
  for (const base::Value& entry : args[0].GetList()) {
    if (!entry.is_dict()) {
      return;
    }
    const std::string* url = entry.GetDict().FindString("url");
    const std::string* title = entry.GetDict().FindString("title");
    if (!url || url->size() > kMaxUrlLength) {
      return;
    }
    const GURL gurl(*url);
    if (!gurl.is_valid() || !gurl.SchemeIsHTTPOrHTTPS()) {
      return;
    }
    std::u16string name;
    if (title) {
      base::TrimWhitespace(base::UTF8ToUTF16(*title), base::TRIM_ALL, &name);
    }
    if (name.size() > kMaxShortcutTitle) {
      return;
    }
    shortcuts.Append(base::DictValue().Set("url", gurl.spec()).Set("title", name));
  }
  profile()->GetPrefs()->SetList(prefs::kNtpShortcuts, std::move(shortcuts));
}

// args: [enabled]. Adds or removes the flag entry; the change applies after
// the next restart (the page says so).
void CustomizeHandler::HandleSetAutoPip(const base::ListValue& args) {
  const std::optional<bool> enabled = BoolArg(args, 0);
  if (!enabled || *enabled == AutoPipEnabled()) {
    return;
  }
  ScopedListPrefUpdate update(g_browser_process->local_state(),
                              flags_ui::prefs::kAboutFlagsEntries);
  if (*enabled) {
    update->Append(kAutoPipFlag);
  } else {
    update->EraseIf([](const base::Value& v) {
      return v.is_string() && v.GetString() == kAutoPipFlag;
    });
  }
  SendState();
}

void CustomizeHandler::ResetAppearance() {
  PrefService* prefs = profile()->GetPrefs();
  ThemeService* theme = ThemeServiceFactory::GetForProfile(profile());
  if (!prefs->IsManagedPreference(::prefs::kBrowserColorScheme)) {
    theme->SetBrowserColorScheme(ThemeService::BrowserColorScheme::kSystem);
  }
  if (!theme->UsingPolicyTheme()) {
    theme->UseDeviceTheme(false);
    theme->SetIsGrayscale(false);
    theme->SetUserColorAndBrowserColorVariant(kDefaultColor, kDefaultVariant);
  }
  prefs->ClearPref(prefs::kThemeSelection);
}

// Reset to default: appearance, layout and its options, toolbar buttons and
// New Tab shortcuts settings. Saved custom themes and the user's shortcut
// list are kept (they are data, not settings).
void CustomizeHandler::HandleResetAll(const base::ListValue& args) {
  PrefService* prefs = profile()->GetPrefs();
  ResetAppearance();
  PinnedToolbarActionsModel* model = PinnedToolbarActionsModel::Get(profile());
  if (model && model->CanUpdate() && !prefs->IsManagedPreference(::prefs::kPinnedActions)) {
    for (const PinnedItem& item : kPinnedItems) {
      model->UpdatePinnedState(item.action, false);
    }
  }
  for (const PrefItem& item : kPrefItems) {
    if (!prefs->IsManagedPreference(item.pref)) {
      prefs->SetBoolean(item.pref, item.default_value);
    }
  }
  prefs->ClearPref(prefs::kNtpShortcutsVisible);
  prefs->ClearPref(prefs::kNtpShortcutsMode);
  prefs->ClearPref(prefs::kLayoutOptions);
  if (!prefs->IsManagedPreference(prefs::kLayout)) {
    prefs->ClearPref(prefs::kLayout);
  }
}

}  // namespace nadhr
