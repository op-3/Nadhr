# Implementation plan: coordinated development phase (from 2026-11-30)

Owner decision (2026-11-30): implement all remaining features together, validate
them at source level, then run **one** comprehensive integration build and fix
its errors with incremental dev builds. No full build per feature.

This file records the design chosen for each module, checked against the real
Chromium 158.0.8127.88 source (gitiles), so work can resume after any break.
Status of each module is tracked in DEVELOPMENT_STATUS.md; nothing here is a
claim that something works.

## Ground rules for this phase

- Existing Chromium files: patches in `patches/nadhr/<area>/`. New files:
  `overlay/<chromium path>` (see BUILDING.md). Strings: `resources/strings/nadhr_strings.json`
  → `devutils/generate_strings.py`.
- Every commit passes `validate.yml` (patch application on Windows and Linux,
  overlay checks, GRIT string resolution, unit tests).
- Compile errors are expected in the first integration build; they are fixed
  with `build-dev.yml` incremental builds on the dev tree, not new full builds.

## Layouts (Classic, Dynamic, Compact default, Vertical, Focus)

Chromium 158 already has native vertical tabs that switch live without losing
tabs: pref `vertical_tabs.enabled` (`prefs::kVerticalTabsEnabled`, registered in
`chrome/browser/ui/tabs/tab_strip_prefs.cc`), observed by
`tabs::VerticalTabStripStateController` (created per normal window in
`BrowserWindowFeatures::Init()`), which makes `BrowserView` swap the tab strip
region in place. Only one tab strip view tree exists at a time.

Design: one integer profile pref `nadhr.layout` (0 Classic, 1 Vertical (was
Modern), 2 Focus, 3 Dynamic, 4 Compact; default 4) acting as a preset. A per-window `NadhrLayoutController` observes it
and writes the existing prefs, which every window already applies live:

| Layout | vertical tabs | bookmark bar | home | forward | collapse |
|---|---|---|---|---|---|
| Classic | off | shown | on | on | - |
| Dynamic | off | New Tab page only | off | on | - (density: dynamic) |
| Compact | off | hidden | off | on | - (density: compact) |
| Vertical | on | hidden | off | on | expanded, expand on hover |
| Focus | on | hidden | off | off | collapsed rail (56 px), expand on hover |

Patches: `tab_strip_prefs.cc` default true; `browser_prefs.cc` registration;
`browser_window_features.{h,cc}` member after the vertical tab controller;
`prefs_util.cc` allowlist; `appearance_page.{html.ts,ts}` dropdown;
`settings_localized_strings_provider.cc` strings; BUILD.gn.
Focus phase 2 (toolbar auto-hide) needs new native code at
`BrowserView::IsToolbarVisible()` / `BrowserViewLayoutDelegateImpl::IsToolbarVisible()`;
Windows has no immersive mode (`ImmersiveModeControllerStub`).

Density (2026-12-01): `NadhrDensity` in `chrome/browser/ui/layout_constants`
(patch `layout/density.patch`) scales tab height 34/32/28, toolbar buttons and
address bar 34/32/28, tab strip padding 6/5/3 and toolbar margins for
standard/dynamic/compact. `SetNadhrDensity()` calls
`ui::TouchUiController::NotifyLayoutChanged()`, which runs the callbacks the
tab strip, toolbar, address bar and toolbar buttons already use for touch
mode, so the change is live. The prefs of a layout are written once for a
profile that never had one applied (`nadhr.layout_applied`), and on every
change; launches only restore the density.

Settings home: `chrome://settings` (route BASIC) shows `<nadhr-settings-home>`
(view `nadhrHome` in settings_main) instead of the first section; menu item
Overview. The gallery `<nadhr-layout-picker>` and the home page are plain JS
modules in `resources/nadhr/shared`, served to Settings by settings_ui.cc and
loaded with a dynamic import (outside the TypeScript build).

Theme: complete upstream (`browser.theme.color_scheme2`, `ThemeService`,
settings already offers Light/Dark/System and accent via `kUserColor`).

## Linux and macOS

- Linux: submodule `upstream/ungoogled-chromium-portablelinux` at tag
  158.0.8127.88-1 (2f00b29). Upstream builds it on free `ubuntu-latest` in
  about 8.5 h (Docker image, lite tarball, `tar|zstd` hand-off, disk cleanup).
  Nadhr Linux patches needed: policy path `/etc/nadhr/policies`
  (`components/policy/core/common/policy_paths.cc`), user data dir
  (`chrome/common/chrome_paths_linux.cc`), native messaging dir
  (`chrome/common/chrome_paths.cc`), desktop file and icon names
  (`chrome/common/channel_info_posix.cc`, `chrome/browser/shell_integration_linux.cc`).
- macOS: high risk. ungoogled-chromium-macos has no 158 tag yet (latest
  157.0.8103.78-1.1) and moved off free GitHub runners (did not finish in ~3
  days; now uses a paid third-party runner service). Free macOS runners have
  about 7 GB RAM. Plan: wait for upstream 158, arm64 non-LTO/non-PGO build
  probe; if the free tier cannot finish, document it (paid runners need owner
  approval). Conflict to handle: Nadhr's `product-name.patch` and the macOS
  `set-bundle-identifier.patch` both edit `MAC_BUNDLE_ID` in BRANDING.
- `devutils/smoke_test.py` is Windows-only; Linux needs `xvfb-run` and
  `/etc/nadhr/policies/managed/*.json`.

## Screenshot (native)

Chosen over a component extension: an extension needs `debugger` (shows the
"started debugging" infobar, too much privilege), runs its picker in the page
DOM (breakable by pages, absent on chrome:// and PDF), and is rate-limited for
full-page stitching. Native code adds nothing to the renderer.

- `chrome/browser/image_editor/screenshot_flow.{h,cc}` exists at 158 (layer over
  the contents view, browser-side event capture, Escape, `ui::GrabViewSnapshot`),
  but has no element mode. Nadhr forks it (BSD) into
  `overlay/chrome/browser/nadhr/screenshot/`: `screenshot_controller`
  (WebContentsUserData), `selection_overlay` (rectangle + element highlight),
  `screenshot_devtools_client` (browser-side `DevToolsAgentHostClient`, untrusted,
  no file access: `DOM.getNodeForLocation` + `DOM.getBoxModel` for elements,
  `Page.captureScreenshot{captureBeyondViewport}` for full page; no infobar),
  `screenshot_toolbar_view`, `screenshot_output` (`ui::ScopedClipboardWriter::WriteImage`,
  PNG via `gfx::PNGCodec` on the thread pool into the download directory; not a
  data: URL, which caps at 2 MiB).
- Patch: `IDC_CONTENT_CONTEXT_NADHR_SCREENSHOT` in `chrome_command_ids.h`;
  `render_view_context_menu.cc`: `kGeneralMap` entry (mandatory, else NOTREACHED),
  item after `IDC_PRINT` in both `AppendPageItems` branches, enabled unless
  `prefs::kDisableScreenshots`, `ExecuteCommand` starts the controller.
- Limits: full page briefly resizes the emulated viewport; cross-site iframes
  select as a whole; protected video captures black.

## Threat protection (in-browser)

ungoogled builds with `safe_browsing_mode=0`: no Safe Browsing throttles, but
`components/security_interstitials/{core,content}` stay compiled.

- Throttle: `content::NavigationThrottle(NavigationThrottleRegistry&)`,
  `static MaybeCreateAndAdd(registry)` called in
  `chrome/browser/chrome_content_browser_client_navigation_throttles.cc` after
  `LookalikeUrlNavigationThrottle::MaybeCreateAndAdd`. Synchronous lookup in
  `WillStartRequest`/`WillRedirectRequest`; main frame:
  `SecurityInterstitialTabHelper::AssociateBlockingPage` + `{CANCEL,
  ERR_BLOCKED_BY_CLIENT, html}` (template: `insecure_form_navigation_throttle.cc`);
  subframe: `BLOCK_REQUEST`; store not loaded yet: proceed (documented).
- Page: subclass `SecurityInterstitialPage`, `interstitial_large.html` with
  `type=SAFEBROWSING` styling, own `IDS_NADHR_THREAT_*` strings (never Google's
  Safe Browsing strings), CC BY attribution escaped into `explanationParagraph`,
  `CommandReceived` enforces the proceed-disabled policy in C++. Controller
  client modelled on `LookalikeUrlControllerClient` (session allowlist + reload).
- Updates: minimal C++ TUF client for exactly what `threat_intel/repository.py`
  produces; Ed25519 via `crypto/sign.h` (`crypto::sign::Verify(ED25519, ...)`,
  `crypto::keypair::PublicKey::FromEd25519PublicKey`), own OLPC canonical JSON
  encoder, `base::JSONReader::ReadDict`, `network::SimpleURLLoader` with the
  browser-wide factory, local-file mirrors via thread-pool reads, 4-6 h timer
  with jitter, keep last good lists on any failure.
- Files: `components/nadhr/threat_protection/` (`:core` host_list,
  canonical_json, tuf_client; `:browser` store + updater; `:content` throttle,
  page, client) and a `ChromeBrowserMainExtraParts`.
- Policies (ids from 1497, after `1496: GeminiEnterpriseUrl`):
  `NadhrThreatProtectionEnabled`, `...ProceedAnywayDisabled`,
  `...AllowlistDomains`, `...UpdateUrl`, `...UpdatesEnabled`; YAML in
  `policy_definitions/NadhrThreatProtection/`, mapping in `kSimplePolicyMap`.

## Shared: Nadhr prefs

One module, `overlay/chrome/browser/nadhr/nadhr_prefs.{h,cc}`, registers every
Nadhr profile pref (`nadhr.layout`, `nadhr.onboarding.completed`,
`nadhr.onboarding.last_step`, `nadhr.performance_mode`, threat-protection prefs)
and local-state pref; `browser_prefs.cc` calls it once per registry.

## Onboarding, New Tab, settings (WebUI)

Upstream facts: ungoogled's `first-run-page.patch` adds chrome://ungoogled-first-run
as a first-run "distribution tab" (would pre-empt ours); `0008-restore-classic-ntp.patch`
makes `NewTabURLDetails::ForProfile` always return a local NTP; first-run
auto-import is already removed. Hosts `welcome`/`welcome-win10` are dropped by
`IsWelcomePageUrl`, so never use them.

- New WebUI template: chrome://management (Lit + `chrome.send`):
  `DefaultWebUIConfig` registered in `RegisterChromeWebUIConfigs()`
  (`chrome_web_ui_configs.cc`, target `chrome/browser/ui/webui:configs`),
  `webui::SetupWebUIDataSource` (standard CSP, Trusted Types),
  `build_webui` resources, pak in `chrome/chrome_paks.gni`, ids in
  `tools/gritsettings/resource_ids.spec`.
- chrome://nadhr-welcome (onboarding): handler with one typed method per
  setting (never arbitrary pref names). Reuses `settings::ImportDataHandler`
  and `settings::DefaultBrowserHandler` (hide the step when policy disables
  it: `SetAsDefaultBrowser` CHECKs). Language: local state
  `language::prefs::kApplicationLocale`, applies after relaunch
  (`chrome::AttemptRestart()`), offered on the Ready step. Search:
  `TemplateURLService::SetUserSelectedDefaultSearchProvider*` (policy wins
  automatically). Theme: `ThemeService::SetBrowserColorScheme`/`SetUserColor`.
- Shown when `nadhr.onboarding.completed` is false: patch
  `StartupBrowserCreatorImpl::DetermineStartupTabs` right after
  `GetDistributionFirstRunTabs` (per profile, survives early close; incognito,
  guest, crash recovery and command-line URLs never reach it). Remove ungoogled's
  `AddFirstRunTabs` line in `chrome_browser_main.cc`; make
  `first_run_service.cc ShouldOpenFirstRun()` false (no sign-in window).
- chrome://nadhr-newtab: patch `NewTabURLDetails::ForProfile` to return it
  and add it to `search::IsNTPURL()`; policy and extension NTP overrides keep
  precedence; the omnibox still shows chrome://newtab. Template:
  chrome://new-tab-page-third-party (most-visited tiles via
  `cr_components/most_visited`).
- Settings: allowlist Nadhr prefs in `PrefsUtil::GetAllowlistedKeys()`.

## Adaptive Resource Engine

Reuses Chromium's engine; every discard protection (`DiscardEligibilityPolicy`:
visible, audible, capturing, forms, user edits, pinned, PDF, DevTools,
notifications...) stays on in all modes, as does urgent discarding.

- Stock local-state prefs (`performance_manager::user_tuning::prefs`):
  `kMemorySaverModeState` (0 off, 2 on), `kMemorySaverModeAggressiveness`
  (0/1/2 = 6 h/4 h/2 h, hard-coded in `MemorySaverModePolicy::GetTimeBeforeDiscardForCurrentMode`),
  `kBatterySaverModeState` (0 off, 1 below 20%, 2 on battery, 3 always),
  `kTabFreezingEnabled`. Applied live by `UserPerformanceTuningManager`.
  Enterprise policies already exist (`HighEfficiencyModeEnabled`,
  `MemorySaverModeSavings`, `BatterySaverModeAvailability`, ...): Nadhr skips
  writing any pref that `IsManaged()`.
- `nadhr.performance_mode` (local state): 0 Adaptive (default), 1 Ultra
  Lightweight, 2 Balanced, 3 Performance. Browser-wide
  `nadhr::PerformanceModeManager` created and started in
  `ChromeBrowserMainExtraPartsPerformanceManager` after the tuning manager.

| | Memory Saver | discard after | Energy Saver | freezing | restore max tabs |
|---|---|---|---|---|---|
| Performance | off | - | below threshold | off | 20 |
| Balanced | on, medium | 4 h | below threshold | on | 20 |
| Ultra Lightweight | on, aggressive | 30 min override | on battery | on | 4 |
| Adaptive | by tier | by tier | by tier | on | by tier |

  Adaptive tiers: total RAM <= 4 GB -> Ultra; <= 8 GB -> aggressive, 1 h, restore
  8; else Balanced. On battery: one tier more aggressive. Available RAM < 15% on
  2+ samples (poll `base::SysInfo` every 30-60 s): 15 min override and one
  `PageDiscardingHelper::DiscardAPage(PROACTIVE)` per sample (eligible pages
  only); relax after 5 min without pressure. All numbers are proposals until
  benchmarked.
- Patches: `memory_saver_mode_policy.{h,cc}` add
  `SetTimeBeforeDiscardOverride(std::optional<base::TimeDelta>)`;
  `background_tab_loading_policy.{h,cc}` production setter for max tabs;
  `chrome_browser_main_extra_parts_performance_manager.{h,cc}` own/start the
  manager; pref registration; settings mode selector (`performance_page`,
  base the patch on the post-ungoogled file).
- Not runtime-switchable (renderer feature flags): intensive wake-up
  throttling (on by default; leave on).
- Open: discarding a tab with an in-progress download (no discard reason
  exists for it) must be tested.
- Performance Center: chrome://nadhr-performance; per-tab/extension/process
  CPU and memory from a `task_manager::TaskManagerInterface` observer, only
  while the page is open; sleeping state and reasons following
  `DiscardsDetailsProviderImpl` (`TabLifecycleUnitExternal`); controls: discard
  now, keep awake (discard exceptions), mode.

## Personalization and advanced features (owner briefs, 2026-12-01)

Audit against Chromium 158.0.8127.88 and ungoogled-chromium 158.0.8127.88-1
(source read through gitiles; nothing in ungoogled's patches disables the
features marked "exists"). Rule: reuse what exists, build only the gaps.

| Feature | In Chromium 158 | Nadhr work |
|---|---|---|
| Light / Dark / Device | `ThemeService::SetBrowserColorScheme`, pref `browser.theme.color_scheme2` (default System), live | Customize Nadhr control |
| Color themes | One seed color + `BrowserColorVariant` (tonal spot, neutral, vibrant, expressive) through Material dynamic color (`ui/color/dynamic_color`), prefs `browser.theme.user_color2` / `color_variant2` / `is_grayscale2`, live; policy `BrowserThemeColor` overrides | 16 presets (seed + variant), custom themes saved in `nadhr.theme.custom`, default Nadhr Indigo (`theme/default-theme.patch`). No second seed exists: the optional second color is used on Nadhr pages only |
| Follow device colors | `ThemeService::UseDeviceTheme` on Windows (WinRT UISettings / DWM registry, change events, no polling); not on Linux | Toggle on Windows; hidden elsewhere |
| Toolbar buttons | `PinnedToolbarActionsModel` (`toolbar.pinned_actions`), `browser.show_home_button`, `show_forward_button`, `pin_split_tab_button`, `tab_search.pinned_to_tabstrip` | Toolbar section; home/forward stored per layout. No pref hides Reload (it stays) |
| Vertical tabs | Width 126-400 px (`vertical_tabs.uncollapsed_width`), collapse, expand on hover; always on the leading side | Width and auto-collapse options; left/right placement not available (leading side: right in Arabic) |
| New Tab shortcuts | `ntp_tiles` custom links / most visited (GN-restricted prefs) | Nadhr NTP: `nadhr.ntp.*` (visible, most visited or my shortcuts, list of up to 12) |
| Split view | Yes, on by default: `IDC_NEW_SPLIT_TAB` (Alt+Shift+N), tab menu, resizable divider (`multi_contents_resize_area`), saved in sessions | Verify in all five layouts |
| Tab hover previews | Yes (`kTabHoverCardImages`, Windows/Linux); discarded tabs never reload for a thumbnail | Keep; toggle later |
| Session restore | Progressive (`background_tab_loading_policy`: 1-4 parallel loads, memory floor) | Nothing to add |
| Profile switcher | Yes (profile menu, picker: create, rename, avatar, switch) | Hide Google-account parts that cannot work |
| Auto Picture-in-Picture | Site-requested auto-PiP (content setting, default Ask); browser-initiated is experimental | Off-by-default setting enabling Chromium's own |
| Tab suspension | Discard protections in `discard_eligibility_policy.cc`; no tab-menu command | "Suspend tab" via those checks |
| Copy tab URLs | Active tab only (`IDC_COPY_URL`) | Selected / all tabs: new |
| Quick Switcher | Tab Search (Ctrl+Shift+A), omnibox @tabs @bookmarks @history; Ctrl+K = focus search | Command palette: new (takes Ctrl+K) |
| Custom shortcuts | None on Windows/Linux | New |
| Workspaces | None (saved tab groups exist) | New, on saved tab groups |
| Privacy Dashboard | None | New |
| Secure updates | None in ungoogled | Design on the existing TUF client; production keys, code signing and hosting are external dependencies |
| uBO CNAME uncloaking | No canonical-name DNS API for extensions; Helium patches //net, the network service and the extension renderer | Deferred until the integration build is green; then own patch with a proxy gate and DoH respected |

Customize Nadhr (implemented, patch-validated): `shared/customize_panel.js`
(modal side sheet, lazy) + `nadhr::CustomizeHandler` (validates every value,
refuses policy-managed settings, pushes state to every open panel and the
New Tab page). Hosts: Settings > Appearance (row) and the New Tab page
(button). Per-layout options live in `nadhr.layout_options` (one entry per
layout; Reset layout removes one entry) and are applied by
LayoutController / FocusToolbarController.
