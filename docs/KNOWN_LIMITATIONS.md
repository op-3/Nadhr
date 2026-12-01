# Known limitations

Every known gap, honestly stated. Remove an entry only when it is fixed and verified.

## Product

- Nadhr is pre-alpha. Windows CI builds exist; none is released or signed.
- Windows only for now. Linux and macOS builds are not wired up.
- UI strings: "Chromium" is replaced in GRIT strings by `utils/name_substitution.py`
  (verified on `chromium_strings.grd` in all locales; **not yet seen in a built
  browser**). Still unbranded: the icons and logos, the executable name
  (`chrome.exe`), the internal `chrome://` scheme, and strings that say "Chrome"
  (not "Chromium"), which have not been reviewed yet.

## Built-in uBlock Origin

Runtime-tested on Windows (blocking, policy off switch, managed storage,
`runtime_blocked_hosts`; see DEVELOPMENT_STATUS.md). Remaining gaps:

- `redirect=empty` (zero-byte resource): Chromium 158 already serves a known,
  empty component resource as an empty 200 response
  (`chrome_url_request_util.cc` `GetResource`). Verified by reading source
  only, not at runtime.
- When the off-switch policy is removed while the browser runs, uBlock Origin
  returns only after a restart.
- Its localised UI (Arabic included) has not been checked in a running browser.
- Only the first launch of a fresh profile was tested; filter-list updates over
  the network were not exercised (the test runs offline against the bundled lists).
- uBlock Origin's code updates only with Nadhr releases. Its filter lists
  update themselves over the network (see PRIVACY.md).

## Windows identity

- The elevation service and system tracing service COM IDs (`elevator_clsid`,
  `elevator_iid`, `tracing_service_*`) are still Chromium's. Changing them
  requires matching changes to the service IDL files. Until then, a
  **system-level** Nadhr install and a system-level Chromium install on the same
  machine could conflict over these registrations. Per-user installs are not
  affected.
- The app container SID prefix for the sandbox is unchanged from Chromium.

## Policy

- The Windows policy key is `Software\Policies\Nadhr` and the template
  generator uses the Nadhr names. The **Linux runtime** policy directory is
  still compiled in as `/etc/chromium/policies` until the Linux platform layer
  is added. The `/etc/nadhr/policies/` path appears only in generated templates.

## Upstream behaviour inherited from ungoogled-chromium

- Safe Browsing is compiled out (`safe_browsing_mode=0`). Nadhr has **no
  phishing or malware URL protection yet**. A privacy-preserving replacement is
  a release requirement (see [SECURITY.md](SECURITY.md#phishing-and-malware-protection)).
- Automatic updates are disabled. Nadhr's own updater is not built yet
  (see [UPDATES.md](UPDATES.md)).
- Widevine: `enable_widevine=true` allows the component to load, but there is
  no component updater to deliver it. DRM-protected streaming is therefore
  expected **not** to work. This is to be confirmed by testing and documented
  in a compatibility policy.

## Threat protection in the browser (not yet compiled)

- Lists are bundled in each release and are as fresh as that release: there
  is no Nadhr-run update server. Organizations can serve fresher lists from
  their own mirror (`threat_intel/` tooling) with the
  NadhrThreatProtectionUpdateUrl and NadhrThreatProtectionTrustedRoot policies.
- Coverage of the openly licensed lists is limited (mainly Poland-targeted);
  see THREAT_PROTECTION.md.
- Navigations that start while the lists are still loading (the first moments
  of a session) wait for them, so the first page may open a little later.
- "Continue anyway" is remembered for the browsing session only.

## Layouts (2026-12-01)

- Browser chrome density (Compact, Dynamic) is process-wide, like touch UI:
  with two profiles open in different layouts, the density of the most
  recently applied one is used in every window.
- Dynamic differs from Classic in density, bookmarks bar (New Tab page only)
  and home button. Tab shapes are Chromium's own in every layout.
- The first launch after updating to the five-layout version writes the
  current layout's prefs once (vertical tabs, bookmarks bar, home and forward
  buttons). Profiles that never chose a layout move from the old default
  (Modern) to Compact; explicit choices keep their stored value.
- Not compiled or runtime-tested yet (see DEVELOPMENT_STATUS.md).

## Personalization (2026-12-01)

- Chromium derives the browser palette from one seed color. A custom
  theme's optional second color is shown on Nadhr pages and in its swatch,
  not in the browser frame.
- Follow device colors exists on Windows only (Chromium has no Linux
  equivalent; Linux has the GTK/Qt system theme instead).
- The vertical tab sidebar is always on the side where reading starts (left
  in English, right in Arabic); Chromium 158 has no setting to move it.
- Reload cannot be hidden from the toolbar (no Chromium pref).
- In Focus, the address bar shortcut and keyboard focus always reveal the
  toolbar, for accessibility; only the top-edge reveal can be turned off.
- Theme changes reach Nadhr's own pages through the customize-state event;
  other open WebUI pages pick up new colors when reloaded.
- Not compiled or runtime-tested yet.

