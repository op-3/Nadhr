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

## Layouts (Classic, Modern default, Focus)

Chromium 158 already has native vertical tabs that switch live without losing
tabs: pref `vertical_tabs.enabled` (`prefs::kVerticalTabsEnabled`, registered in
`chrome/browser/ui/tabs/tab_strip_prefs.cc`), observed by
`tabs::VerticalTabStripStateController` (created per normal window in
`BrowserWindowFeatures::Init()`), which makes `BrowserView` swap the tab strip
region in place. Only one tab strip view tree exists at a time.

Design: one integer profile pref `nadhr.layout` (0 Classic, 1 Modern, 2 Focus;
default 1) acting as a preset. A per-window `NadhrLayoutController` observes it
and writes the existing prefs, which every window already applies live:

| Layout | vertical tabs | bookmark bar | home | forward | collapse |
|---|---|---|---|---|---|
| Classic | off | shown | on | on | - |
| Modern | on | hidden | off | on | expanded, expand on hover |
| Focus | on | hidden | off | off | collapsed rail (56 px), expand on hover |

Patches: `tab_strip_prefs.cc` default true; `browser_prefs.cc` registration;
`browser_window_features.{h,cc}` member after the vertical tab controller;
`prefs_util.cc` allowlist; `appearance_page.{html.ts,ts}` dropdown;
`settings_localized_strings_provider.cc` strings; BUILD.gn.
Focus phase 2 (toolbar auto-hide) needs new native code at
`BrowserView::IsToolbarVisible()` / `BrowserViewLayoutDelegateImpl::IsToolbarVisible()`;
Windows has no immersive mode (`ImmersiveModeControllerStub`).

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

## Pending research (to be filled in)

First-run onboarding, New Tab, settings WebUI; screenshot tool; Adaptive
Resource Engine; in-browser threat protection.
