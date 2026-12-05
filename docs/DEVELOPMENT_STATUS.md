# Development status

Last updated: 2026-11-30. This file lists only what has actually been done and
verified. It gives no completion percentages.

## Current stage

**Stage 1: environment and upstream foundation**: first Windows build done
(run 45891287269, 2026-11-27/28). Built-in uBlock Origin runtime-tested and merged (PR #2, 2026-11-30). Next: Stage 2.

## Verification levels

Each feature is at exactly one level. It moves up only with recorded evidence.

1. **Implemented:** code or patch written.
2. **Patch-validated:** applies to the pinned Chromium release with the
   upstream patches (`validate_patches.py --remote`, CI).
3. **Compiled:** built successfully in CI.
4. **Runtime-tested:** observed working in a running Nadhr build (smoke test or
   recorded manual test).
5. **Production-verified:** runtime-tested on every supported platform and
   covered by release checks.

| Feature | Level | Where |
|---|---|---|
| Product name and company (`BRANDING`) | 4. runtime-tested (Windows): the executable's version resource reads ProductName "Nadhr", CompanyName "The Nadhr Authors" (run 45891287269) | main |
| Windows install identity (user data dir, ProgIDs, registry, GUIDs) | 4. runtime-tested (user data dir only): the default profile is created in `%LOCALAPPDATA%\Nadhr\User Data` and no `Chromium` directory appears (smoke runs 46389317075 on main build 45891287269, and 46389702845). ProgIDs, registry and the installer are not yet tested. | main |
| Policy namespace (`Software\Policies\Nadhr`, template names) | 3. compiled; policy enforcement not yet tested | main |
| UI string branding (Nadhr, Arabic نظر), translations preserved | 3. compiled (name substitution ran in the build). The UI text has not yet been seen in a running browser. | main |
| Launch smoke test (JS, branding, default profile, blocking, uBlock policies) | 4. working on real builds. The first default-profile check was invalid (headless mode always uses a temporary profile); it now opens a real window. `smoke.yml` re-runs it against an earlier build in minutes. | main |
| Built-in uBlock Origin: bundle, component load, restricted privileges, l10n | 4. runtime-tested (Windows, build 46136614194, smoke re-run 46389702845): blocks EasyList's `/banner_ads/` while a control request on the same page loads; respects `runtime_blocked_hosts` like an ordinary extension (Chromium exempts component extensions). Localisation not yet seen in the UI. | main |
| uBlock Origin: enterprise managed configuration | 4. runtime-tested (build 46136614194, smoke re-run 46389702845): `3rdparty` managed storage `toOverwrite.filters` adds a filter that blocks. | main |
| uBlock Origin: enterprise off switch (explicit ID block) | 4. runtime-tested (build 46136614194, smoke re-run 46389702845): its ID in `ExtensionInstallBlocklist` or `ExtensionSettings` (`blocked`) turns it off; a `*` blocklist entry leaves it on. | main |
| uBlock Origin `redirect=empty` | no patch needed. Upstream code path read, not runtime-tested. | n/a |
| Threat protection mirror tooling: NTPL list format, licence-gated providers, PSL and never-block guards, TUF-signed static repository, reference client | 1. implemented and tested (20 tests, including tamper, rollback, freeze and foreign-key attacks). Real-data dry run: 130,935 distinct hosts from CERT Polska, DurableNapkin and NetAPI related-phishing (deduplicated), about 1.0 MB. | main (`threat_intel/`) |
| Threat protection in the browser (list store, navigation check, warning page, C++ TUF updater, policies) | not started. Design in docs/THREAT_PROTECTION.md. | n/a |
| Default filter lists limited to licence-approved ones | 3. compiled (9 lists default-eligible, 38 off in build 46136614194) | main |
| Global phishing coverage with permitted sources | **inadequate**: the permitted set is mainly Poland-targeted (see THREAT_PROTECTION.md, Limits) | n/a |
| Windows build pipeline (x64) | 4. working: run 45891287269 passed all 16 stages, packaging (installer + portable zip, 337 MB artifact) and the smoke test. Builds 1 and 2 had failed in stage 1 (clone path bug, fixed in bb201e9). | main |
| Fast development build workflow (incremental resync, non-official static dev build, -j 4, zstd hand-off, setup skipping) | 3. compiled: seed 46240021941 built the full browser in 6 stages (about 25 h; timings in BUILDING.md). 8 resync tests; the archive self-test (long path, symlink, must use zstd) passes on a runner, but on the real tree tar\|zstd fell back to 7-Zip in every stage (cause now logged). Incremental rebuild not yet measured. | main |
| Layouts, design system, onboarding, New Tab, screenshot tool, performance engine, updater, Linux, macOS | not started | n/a |

## Done and verified

| Item | Evidence |
|---|---|
| Upstream baseline pinned (Chromium 158.0.8127.88, ungoogled-chromium 158.0.8127.88-1, ungoogled-chromium-windows 158.0.8127.88-1.1) | submodule commits in [ARCHITECTURE.md](ARCHITECTURE.md#baseline) |
| Nadhr patch layer and series | `patches/series` |
| Identity patches: product name, Windows install identity, policy namespace | `devutils/validate_patches.py --remote` applies all three cleanly to 158.0.8127.88. A negative test (corrupted context line) fails as expected. |
| No upstream patch touches the same files as Nadhr's patches | validator's "stack under test" output |
| Windows build driver adapted to the layered patch stack | `platforms/windows/build.py`; full CI build succeeded (run 45891287269) |
| CI: patch validation workflow, 16-stage Windows build workflow, Dependabot | `.github/`. `validate` passed on GitHub (run 45886591706). |
| Repository published at https://github.com/op-3/Nadhr. History audited before publishing (no credentials, keys or binaries; commit email set to the GitHub no-reply address). | 2026-11-26 |
| Launch smoke test (JS, branding, default profile, blocking, uBlock policies) | 4. working on real builds. The first default-profile check was invalid (headless mode always uses a temporary profile); it now opens a real window. `smoke.yml` re-runs it against an earlier build in minutes. | main |
| UI string branding with translation-safe fingerprint re-keying (English "Nadhr", Arabic "نظر") | `devutils/verify_name_substitution.py`: 81 locales, 68,607 translations, none lost. Negative control fails as expected. |
| **First Nadhr build, launched** | Run 45891287269 (commit bb201e9): Chromium 158.0.8127.88 with ungoogled-chromium and Nadhr patches compiled in 16 CI stages and packaged. On a fresh Windows runner the packaged browser loaded a page over HTTP and ran JavaScript (PASS), and its executable reports ProductName "Nadhr" (PASS). Evidence: artifact `smoke-test-evidence`. |

## Coordinated development phase (from 2026-11-30)

Owner decision: all remaining features are implemented together with
source-level checks, then built once in a comprehensive integration build
(plan and per-module designs: [IMPLEMENTATION_PLAN.md](IMPLEMENTATION_PLAN.md)).
Until that build, new modules are at most **patch-validated**; none is
compiled or runtime-tested in the browser.

Source-level checks now run in CI on every push: patch application (Windows
and Linux layers), overlay files new and unpatched, GN labels exist, C++
includes exist, GRIT string resolution in English and Arabic, WebUI resource
list, and WebUI pages rendered in a real browser with a fake backend.

### Integration build: compiled and runtime-tested (2026-12-04)

Latest: run 47434718790 (commit 0c2b891 on five-layouts) passed the build,
the launch smoke test (uBlock blocking and policies, branding, default
profile) and every browser test below, Settings gallery included.

Release run 47414395649 (branch five-layouts) passed all 16 stages,
packaging and the launch smoke test. It resumed the saved state of earlier
runs (46963940851, 47054748790, 47075109842, 47101174057, 47151936551),
whose compile, link and packaging errors were fixed one by one.
`devutils/browser_tests.py` against that build (smoke run 47432668741,
headless and headful, temporary profiles):

| Check | Result |
|---|---|
| Onboarding | PASS: 10 steps, heading "Welcome to Nadhr" |
| Arabic | PASS: dir=rtl, heading "مرحبًا بك في نظر" |
| New Tab | PASS: search box, origin chrome://nadhr-newtab |
| Performance Center | PASS: 8 processes listed |
| Adaptive Resource Engine | PASS: performance_mode 3 applied; Memory Saver configured |
| Layouts (prefs) | PASS: new profile defaults to Compact (4); each of the five layouts sets vertical tabs, home and forward buttons as specified |
| Layouts (real windows, en and ar) | PASS: page area per layout Classic 1028x603, Dynamic 1028x646, Compact 1028x660, Vertical 788x674, Focus 972x723; switching back to Compact restores 1028x660. Window screenshots of all five layouts in both languages are in the smoke-test-evidence artifact |
| Threat protection | PASS: a host on a signed-layout test list shows the warning page before DNS; an unlisted host is not warned |
| Settings home | PASS: "Nadhr Settings", 12 cards |
| Settings layout gallery | PASS in run 47434718790 (commit after the fix): 5 cards, Compact selected; screenshots show the gallery in English and mirrored in Arabic. (It failed in 47414395649: its code had landed in a macOS-only block.) |
| Screenshot tool, Quick Switcher, Customize panel, tab menu items | compiled; not yet runtime-tested (native menu and keyboard interaction) |

Seen in the screenshots, not yet fixed: the Settings page logo is still
Chromium's, and chromedriver's "controlled by automated test software" bar
says "Chrome" (test-only).

| Module | Level | Notes |
|---|---|---|
| Five layouts: Classic, Dynamic, Compact (default for new profiles), Vertical (formerly Modern; same stored value), Focus. Browser chrome density for Compact/Dynamic. Shared five-card layout gallery in Settings > Appearance and onboarding. Nadhr Settings home page at chrome://settings | 4. runtime-tested (Windows, run 47434718790): default Compact, prefs and window geometry of all five layouts in en/ar, Settings home and gallery; screenshots in the smoke-test-evidence artifact. Not yet tested: policy lock (NadhrBrowserLayout) in a real browser, onboarding gallery | Reuses Chromium 158's live vertical tabs; density changes layout constants and relayouts through the touch-UI callbacks. Owner request 2026-12-01. Not compiled yet; runtime checks (prefs, live geometry, screenshots) are in browser_tests.py. |
| Customize Nadhr panel (Settings > Appearance, New Tab): Light/Dark/Device, 16 color presets (default Nadhr Indigo), custom themes (create, edit, rename, delete, hex validation, preview), follow device colors (Windows), layout gallery, per-layout options (density, bookmarks bar, home/forward, sidebar width and auto-collapse, Focus auto-hide and top-edge reveal), toolbar buttons, New Tab shortcuts (hidden / most visited / my shortcuts) | 2. patch-validated (branch five-layouts); panel rendered 8/8 (4 flows x en/ar, incl. managed) and New Tab 8/8 with a fake backend | Reuses ThemeService, PinnedToolbarActionsModel and toolbar prefs; no new theme engine. Not compiled yet. |
| Nadhr strings (GRIT, Arabic) | 2. patch-validated; GRIT resolves all strings in en and ar | |
| Design system (tokens, components) | 1. implemented; rendered in Edge (English, Arabic, dark) | |
| First-run onboarding (10 steps) | 2. patch-validated; front end rendered 20/20 (10 steps x en/ar) with a fake backend | C++ handler not compiled |
| New Tab page (chrome://nadhr-newtab: search classified like the address bar, shortcuts) | 2. patch-validated; front end rendered 4/4 (en/ar, with and without history) | C++ not compiled |
| Adaptive Resource Engine (Adaptive default, Ultra Lightweight, Balanced, Performance) | 2. patch-validated | Drives Chromium's Memory Saver, Energy Saver and tab freezing; every discard protection unchanged; default mode applied on first run; managed prefs never written. Timing values are proposals, not yet benchmarked. |
| Performance Center (chrome://nadhr-performance) | 2. patch-validated; front end rendered 4/4 (en/ar, live and managed) | Task-manager data only while the page is open |
| Threat protection in the browser: NTPL matcher (C++ port of listformat.py), list store, navigation check, warning page (en/ar) | 4. runtime-tested (Windows, runs 47414395649 and 47434718790): listed host warned before DNS, unlisted host not warned. Not yet tested: bundled lists on a real phishing host, proceed and allowlist policies | Reads lists installed by the signed-update client (same layout as threat_intel/client.py). Policy prefs: enabled, allowlist, proceed allowed (policy definitions pending). In-browser TUF updater not written yet. Matcher parity with the Python reference to be tested in the integration build. |
| Nadhr enterprise policies: NadhrThreatProtectionEnabled, ...ProceedAnywayAllowed, ...AllowlistDomains, NadhrBrowserLayout, NadhrPerformanceMode, NadhrSkipOnboarding | 2. patch-validated; loaded by Chromium's own policy template loader with all 1,435 upstream policies (ids 1497-1502) | NadhrBrowserLayout locks the preset; the individual Chromium prefs it sets (vertical tabs, bookmark bar) keep their own policies |
| Screenshot: page context menu "Take Screenshot" (Select Region, Select Element, Save Visible, Save Full Page), preview with Download PNG / Copy / Cancel, Escape cancels | 2. patch-validated | Region uses Chromium's ScreenshotFlow; element/visible/full page use a browser-side DevTools session (no infobar, nothing injected). Full page capped at 16,384 CSS px. Disabled by the DisableScreenshots policy. |
| In-browser signed updates for threat lists (C++ TUF client: root rotation, rollback, freeze and mix-and-match checks, Ed25519, length + SHA-256 targets; atomic install) | 2. patch-validated | Off unless policy sets NadhrThreatProtectionUpdateUrl and NadhrThreatProtectionTrustedRoot (https or file:// mirrors). Canonical JSON must match python-tuf byte for byte: to be confirmed against threat_intel/repository.py output in the integration build. |
| Bundled threat lists (owner decision 2026-11-30) | 2. implemented; `threat_intel.build bundle` dry run on live providers: 3 lists, 131,548 distinct hosts, about 1 MB, all licence gates passed | Built before compiling into out/Default/nadhr_threat_lists, shipped in the installer and portable zip next to chrome.dll; used until a signed update installs newer lists. Protection works from first launch and offline. |
| Focus layout auto-hiding toolbar | 2. patch-validated | Revealed by the pointer at the top edge, address bar focus (Ctrl+L, Alt+D) or keyboard focus in the toolbar; hides 0.7 s after the pointer leaves. Normal windows only. |
| Linux identity (profile ~/.config/nadhr, /etc/nadhr/policies, nadhr.desktop, icon and URL scheme) | 2. patch-validated | |
| Linux build pipeline: platforms/linux (upstream portablelinux container + Nadhr layers), build-linux.yml (prepare + 6 stages, tar.xz package, Xvfb smoke and feature tests) | 1. implemented; workflow parses; not run | AppImage not produced yet (tar.xz only) |
| Runtime feature tests: devutils/browser_tests.py (chromedriver): onboarding, Arabic RTL, New Tab, Performance Center, Adaptive Resource Engine, layouts, threat protection; smoke_test.py now also on Linux | 1. implemented; run after every build | Screenshot needs the native context menu: manual check |
| macOS source integration (build deferred, owner decision 2026-11-30) | not started | |

## In progress

- **Dev seed on main with uBlock Origin, run 46390086493** (2026-11-30).
  Merging PR #2 changed dev base inputs, so the previous dev tree (run
  46240021941, which compiled fully in 6 stages, about 25 h) cannot be
  resynced. Earlier seed failures were dev-only defaults: a component-build
  link (46138914484) and precompiled headers with LLVM 23 (46168333592); both
  are now off. The tar|zstd hand-off fell back to 7-Zip in every stage of
  46240021941 without a logged reason; this run logs it.

## Owner decisions

- 2026-11-26: full Chromium builds run on GitHub Actions only (free tier,
  no paid runners). No Visual Studio, Windows SDK or Chromium tree on the
  development laptop. Local work is limited to source changes, patch validation
  and lightweight tests.

## Built-in uBlock Origin (merged, PR #2, 2026-11-30)

uBlock Origin 1.77.2 (official MV2 release, SHA-256 pinned), loaded as a
component extension with ordinary extension privileges. Integration build
46136614194 compiled and packaged it (9 stages at `-j 2`). Runtime evidence
(smoke run 46389702845, artifact `smoke-test-evidence`), all PASS:

- blocks `/banner_ads/late.gif` (EasyList, offline) while `/ok/late.gif` loads;
- `"*"` in `ExtensionInstallBlocklist` leaves it on;
- its ID in `ExtensionInstallBlocklist`, or `ExtensionSettings`
  `installation_mode: blocked`, turns it off;
- `runtime_blocked_hosts` keeps it off a blocked host;
- managed storage `toOverwrite.filters` adds a working admin filter;
- default profile in `%LOCALAPPDATA%\Nadhr\User Data`, no `Chromium` directory.

## Not started

Everything else in [PRODUCT_REQUIREMENTS.md](PRODUCT_REQUIREMENTS.md), including
layouts, the Adaptive Resource Engine, Arabic/English UI localisation, updates,
Linux and macOS builds, sync, and all benchmarks.

## Development machine (2026-11-26)

- Windows 11 Pro, Intel Core i7-1265U (10 cores / 12 threads, 15 W), 31.6 GB RAM,
  about 142 GB free on C:.
- Present: Git, GitHub CLI, Python 3.15, Node 26.
- Missing for a native build: Visual Studio 2022 C++ workload, Windows SDK 10.0.28000.0.
- A full local official build is expected to take well over 12 hours on this CPU.
  The free GitHub-hosted staged build is the primary path for full builds. Local
  builds are for incremental development.
