// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chrome/browser/ui/webui/nadhr/nadhr_onboarding_handler.h"

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include "base/functional/bind.h"
#include "base/strings/utf_string_conversions.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/lifetime/application_lifetime.h"
#include "chrome/browser/nadhr/nadhr_pref_names.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/search_engines/template_url_service_factory.h"
#include "chrome/browser/themes/theme_service.h"
#include "chrome/browser/themes/theme_service_factory.h"
#include "chrome/common/pref_names.h"
#include "chrome/common/webui_url_constants.h"
#include "components/content_settings/core/browser/cookie_settings.h"
#include "components/content_settings/core/common/pref_names.h"
#include "components/language/core/browser/pref_names.h"
#include "components/nadhr/ublock_ids.h"
#include "components/prefs/pref_service.h"
#include "components/search_engines/template_url.h"
#include "components/search_engines/template_url_service.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_ui.h"
#include "content/public/common/referrer.h"
#include "extensions/buildflags/buildflags.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/page_transition_types.h"
#include "url/gurl.h"

#if BUILDFLAG(ENABLE_EXTENSIONS_CORE)
#include "extensions/browser/extension_registry.h"
#endif

namespace nadhr {

namespace {

// UI languages offered during onboarding (Nadhr's two first-class
// languages). Every other locale stays selectable in Settings > Languages.
const char* const kOfferedLanguages[] = {"en-US", "ar"};

bool Contains(const std::vector<std::string>& list, const std::string& value) {
  return std::ranges::find(list, value) != list.end();
}

std::vector<std::string> LanguageChoices() {
  std::vector<std::string> codes(std::begin(kOfferedLanguages), std::end(kOfferedLanguages));
  const std::string& current = g_browser_process->GetApplicationLocale();
  if (!Contains(codes, current)) {
    codes.push_back(current);
  }
  return codes;
}

std::optional<int> IntArg(const base::ListValue& args, size_t index, int min, int max) {
  if (args.size() <= index || !args[index].is_int()) {
    return std::nullopt;
  }
  const int value = args[index].GetInt();
  if (value < min || value > max) {
    return std::nullopt;
  }
  return value;
}

std::optional<bool> BoolArg(const base::ListValue& args, size_t index) {
  if (args.size() <= index || !args[index].is_bool()) {
    return std::nullopt;
  }
  return args[index].GetBool();
}

}  // namespace

OnboardingHandler::OnboardingHandler() = default;
OnboardingHandler::~OnboardingHandler() = default;

Profile* OnboardingHandler::profile() {
  return Profile::FromWebUI(web_ui());
}

void OnboardingHandler::RegisterMessages() {
  const struct {
    const char* name;
    void (OnboardingHandler::*method)(const base::ListValue&);
  } kMessages[] = {
      {"getOnboardingState", &OnboardingHandler::HandleGetState},
      {"saveOnboardingStep", &OnboardingHandler::HandleSaveStep},
      {"setOnboardingLanguage", &OnboardingHandler::HandleSetLanguage},
      {"setOnboardingLayout", &OnboardingHandler::HandleSetLayout},
      {"setOnboardingTheme", &OnboardingHandler::HandleSetTheme},
      {"setOnboardingSearchEngine", &OnboardingHandler::HandleSetSearchEngine},
      {"setOnboardingThreatProtection", &OnboardingHandler::HandleSetThreatProtection},
      {"setOnboardingBlockThirdPartyCookies",
       &OnboardingHandler::HandleSetBlockThirdPartyCookies},
      {"setOnboardingPerformanceMode", &OnboardingHandler::HandleSetPerformanceMode},
      {"completeOnboarding", &OnboardingHandler::HandleComplete},
  };
  for (const auto& message : kMessages) {
    web_ui()->RegisterMessageCallback(
        message.name, base::BindRepeating(message.method, base::Unretained(this)));
  }
}

base::DictValue OnboardingHandler::BuildState() {
  PrefService* prefs = profile()->GetPrefs();
  PrefService* local_state = g_browser_process->local_state();
  base::DictValue state;

  state.Set("step", prefs->GetInteger(prefs::kOnboardingLastStep));
  state.Set("layout", prefs->GetInteger(prefs::kLayout));
  state.Set("layoutManaged", prefs->IsManagedPreference(prefs::kLayout));

  // Language (local state; applies after a relaunch).
  const std::string startup = g_browser_process->GetApplicationLocale();
  const std::string chosen = local_state->GetString(language::prefs::kApplicationLocale);
  base::ListValue languages;
  for (const std::string& code : LanguageChoices()) {
    languages.Append(base::DictValue()
                         .Set("code", code)
                         .Set("name", l10n_util::GetDisplayNameForLocale(
                                          code, code, /*is_for_ui=*/true)));
  }
  state.Set("languages", std::move(languages));
  state.Set("language", chosen.empty() ? startup : chosen);
  state.Set("startupLanguage", startup);
  state.Set("languageManaged",
            local_state->IsManagedPreference(language::prefs::kApplicationLocale));
  state.Set("relaunchNeeded", !chosen.empty() && chosen != startup);

  // Theme.
  ThemeService* theme = ThemeServiceFactory::GetForProfile(profile());
  state.Set("theme", static_cast<int>(theme->GetBrowserColorScheme()));
  state.Set("themeManaged", prefs->IsManagedPreference(::prefs::kBrowserColorScheme));

  // Search engines: the prepopulated ones.
  TemplateURLService* search = TemplateURLServiceFactory::GetForProfile(profile());
  base::ListValue engines;
  for (const TemplateURL* url : search->GetTemplateURLs()) {
    if (url->prepopulate_id() <= 0 || url->type() != TemplateURL::NORMAL) {
      continue;
    }
    engines.Append(base::DictValue()
                       .Set("id", url->prepopulate_id())
                       .Set("name", url->short_name())
                       .Set("host", GURL(url->url()).host()));
  }
  state.Set("searchEngines", std::move(engines));
  const TemplateURL* default_engine = search->GetDefaultSearchProvider();
  state.Set("defaultSearchEngine", default_engine ? default_engine->prepopulate_id() : 0);
  state.Set("searchManaged", search->is_default_search_managed());

  // Privacy and security.
  bool blocking = true;
#if BUILDFLAG(ENABLE_EXTENSIONS_CORE)
  blocking = extensions::ExtensionRegistry::Get(profile())->enabled_extensions().Contains(
      kUBlockOriginComponentId);
#endif
  state.Set("contentBlockingEnabled", blocking);
  state.Set("threatProtection", prefs->GetBoolean(prefs::kThreatProtectionEnabled));
  state.Set("threatProtectionManaged",
            prefs->IsManagedPreference(prefs::kThreatProtectionEnabled));
  state.Set("blockThirdPartyCookies",
            prefs->GetInteger(::prefs::kCookieControlsMode) ==
                static_cast<int>(content_settings::CookieControlsMode::kBlockThirdParty));
  state.Set("cookiesManaged", prefs->IsManagedPreference(::prefs::kCookieControlsMode));

  // Performance (local state, browser-wide).
  state.Set("performanceMode", local_state->GetInteger(prefs::kPerformanceMode));
  state.Set("performanceManaged", local_state->IsManagedPreference(prefs::kPerformanceMode));
  return state;
}

void OnboardingHandler::HandleGetState(const base::ListValue& args) {
  if (args.empty()) {
    return;
  }
  AllowJavascript();
  ResolveJavascriptCallback(args[0], BuildState());
}

void OnboardingHandler::HandleSaveStep(const base::ListValue& args) {
  if (auto step = IntArg(args, 0, 0, 9)) {
    profile()->GetPrefs()->SetInteger(prefs::kOnboardingLastStep, *step);
  }
}

void OnboardingHandler::HandleSetLanguage(const base::ListValue& args) {
  PrefService* local_state = g_browser_process->local_state();
  if (args.empty() || !args[0].is_string() ||
      local_state->IsManagedPreference(language::prefs::kApplicationLocale)) {
    return;
  }
  const std::string& code = args[0].GetString();
  if (Contains(LanguageChoices(), code)) {
    local_state->SetString(language::prefs::kApplicationLocale, code);
  }
}

void OnboardingHandler::HandleSetLayout(const base::ListValue& args) {
  if (profile()->GetPrefs()->IsManagedPreference(prefs::kLayout)) {
    return;  // Set by policy.
  }
  if (auto layout = IntArg(args, 0, 0, static_cast<int>(Layout::kMaxValue))) {
    // LayoutController applies it to every open window.
    profile()->GetPrefs()->SetInteger(prefs::kLayout, *layout);
  }
}

void OnboardingHandler::HandleSetTheme(const base::ListValue& args) {
  auto value = IntArg(args, 0, 0,
                      static_cast<int>(ThemeService::BrowserColorScheme::kMaxValue));
  if (value && !profile()->GetPrefs()->IsManagedPreference(::prefs::kBrowserColorScheme)) {
    ThemeServiceFactory::GetForProfile(profile())->SetBrowserColorScheme(
        static_cast<ThemeService::BrowserColorScheme>(*value));
  }
}

void OnboardingHandler::HandleSetSearchEngine(const base::ListValue& args) {
  TemplateURLService* search = TemplateURLServiceFactory::GetForProfile(profile());
  if (args.empty() || !args[0].is_int() || search->is_default_search_managed()) {
    return;
  }
  const int id = args[0].GetInt();
  for (const TemplateURL* url : search->GetTemplateURLs()) {
    if (url->prepopulate_id() == id && id > 0 && url->type() == TemplateURL::NORMAL) {
      search->SetUserSelectedDefaultSearchProviderByPrepopulateId(id);
      return;
    }
  }
}

void OnboardingHandler::HandleSetThreatProtection(const base::ListValue& args) {
  PrefService* prefs = profile()->GetPrefs();
  if (auto on = BoolArg(args, 0);
      on && !prefs->IsManagedPreference(prefs::kThreatProtectionEnabled)) {
    prefs->SetBoolean(prefs::kThreatProtectionEnabled, *on);
  }
}

void OnboardingHandler::HandleSetBlockThirdPartyCookies(const base::ListValue& args) {
  PrefService* prefs = profile()->GetPrefs();
  if (auto on = BoolArg(args, 0);
      on && !prefs->IsManagedPreference(::prefs::kCookieControlsMode)) {
    prefs->SetInteger(::prefs::kCookieControlsMode,
                      static_cast<int>(*on ? content_settings::CookieControlsMode::kBlockThirdParty
                                           : content_settings::CookieControlsMode::kIncognitoOnly));
  }
}

void OnboardingHandler::HandleSetPerformanceMode(const base::ListValue& args) {
  PrefService* local_state = g_browser_process->local_state();
  if (auto mode = IntArg(args, 0, 0, static_cast<int>(PerformanceMode::kMaxValue));
      mode && !local_state->IsManagedPreference(prefs::kPerformanceMode)) {
    local_state->SetInteger(prefs::kPerformanceMode, *mode);
  }
}

void OnboardingHandler::HandleComplete(const base::ListValue& args) {
  profile()->GetPrefs()->SetBoolean(prefs::kOnboardingCompleted, true);
  if (BoolArg(args, 0).value_or(false)) {
    // The new UI language needs a restart; the session (tabs) is restored.
    chrome::AttemptRestart();
    return;
  }
  web_ui()->GetWebContents()->GetController().LoadURL(
      GURL(chrome::kChromeUINewTabURL), content::Referrer(),
      ui::PAGE_TRANSITION_AUTO_TOPLEVEL, std::string());
}

}  // namespace nadhr
