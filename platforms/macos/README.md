# macOS (build deferred)

macOS remains a product requirement. The owner decided on 2026-11-30 to
defer the full macOS build until a reliable build environment exists, rather
than spend days on runs that are likely to fail.

## Why it is deferred

- **No upstream 158 release.** ungoogled-chromium-macos has no tag for
  158.0.8127.88 yet; its latest is 157.0.8103.78-1.1 (84768e74). Nadhr's macOS
  layer must sit on a matching upstream layer.
- **Free runners are not enough.** Upstream moved its macOS builds off
  GitHub-hosted runners (PR #305: "the GitHub runner took ~3 days (and did not
  finish)"). Free macOS runners have about 7 GB of RAM, too little for the
  Chromium Framework link. Paid runners need the owner's approval.

## What is ready

- All Nadhr patches and overlay files are platform-neutral, or guarded for
  Windows/Linux, except the items below.
- Policy: macOS reads managed preferences for the bundle ID, which comes from
  `chrome/app/theme/chromium/BRANDING` (`MAC_BUNDLE_ID`, set by
  `patches/nadhr/branding/product-name.patch`): `/Library/Managed
  Preferences/<bundle id>.plist`.
- Threat lists: `ThreatListStore::BundledDir()` reads `nadhr_threat_lists`
  next to the framework (`base::DIR_MODULE`); the macOS package must copy
  `out/Default/nadhr_threat_lists` into the framework's Resources.

## Steps when the build is resumed

1. Add `upstream/ungoogled-chromium-macos` at the 158 tag as a submodule and a
   `macos` entry in `devutils/validate_patches.py` `LAYERS`.
2. Resolve the one known conflict: the macOS layer's
   `set-bundle-identifier.patch` and Nadhr's `product-name.patch` both edit
   `MAC_BUNDLE_ID` in BRANDING. Skip the upstream patch when applying the
   macOS layer (Nadhr's sets the identifier).
3. Port `platforms/linux/build.sh` to the macOS layer's scripts
   (`retrieve_and_unpack_resource.sh`, `build.sh`); start arm64 with
   `chrome_pgo_phase=0`, `use_thin_lto=false`, `symbol_level=0`,
   `concurrent_links=1` to fit the memory.
4. Package with ad-hoc signing and a .dmg (upstream `sign_and_package_app.sh`
   with Nadhr's bundle and helper names). Developer ID signing and
   notarization cost money and need the owner's approval.
5. Run `devutils/smoke_test.py` and `devutils/browser_tests.py`; macOS policy
   tests write `/Library/Managed Preferences` (needs a macOS branch in
   smoke_test.py).
