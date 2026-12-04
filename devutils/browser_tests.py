#!/usr/bin/env python3
# Copyright 2026 The Nadhr Authors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Runtime tests of Nadhr's own features in a real built browser.

Drives the browser through chromedriver's HTTP API (W3C WebDriver; standard
library only) and checks each feature where it actually runs:

  onboarding   chrome://nadhr-welcome renders its 10 steps
  arabic       the onboarding in Arabic is right-to-left and translated
  newtab       chrome://newtab is Nadhr's New Tab page
  performance  the Performance Center shows live per-process data
  engine       the default mode was applied on first run; a mode change from
               the Performance Center reaches Chromium's Memory Saver prefs
  settings     chrome://settings opens on the Nadhr Settings home page; the
               Appearance page shows the five-card layout gallery
  layouts      a new profile starts in Compact; Settings switches the five
               layouts and the Chromium prefs each is made of follow
  layout-ui    in a real window, each layout changes the browser chrome live
               (page area grows from Classic to Dynamic to Compact; Vertical
               narrows it; Focus hides the toolbar); window screenshots of
               every layout with --screenshots DIR (Windows)
  threat       a host on an installed threat list gets the warning page,
               an unlisted host does not

The screenshot tool needs the native context menu and is checked by hand.

    python devutils/browser_tests.py path/to/chrome[.exe] [--chromedriver PATH]
"""

import argparse
import json
import os
import re
import socket
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT))
from threat_intel import listformat  # pylint: disable=wrong-import-position

THREAT_HOST = 'threat.nadhr.test'
SAFE_HOST = 'safe.nadhr.test'


class Driver:
    """A minimal W3C WebDriver client for chromedriver."""

    def __init__(self, chromedriver, browser, user_data_dir, extra_args=(),
                 headless=True):
        with socket.socket() as s:
            s.bind(('127.0.0.1', 0))
            self.port = s.getsockname()[1]
        self.proc = subprocess.Popen([str(chromedriver), f'--port={self.port}'],
                                     stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.base = f'http://127.0.0.1:{self.port}'
        for _ in range(100):
            try:
                self._call('GET', '/status')
                break
            except OSError:
                time.sleep(0.1)
        args = ['--no-first-run', f'--user-data-dir={user_data_dir}', *extra_args]
        if headless:
            args += ['--headless=new', '--disable-gpu']
        caps = {'capabilities': {'alwaysMatch': {
            'browserName': 'chrome',
            'goog:chromeOptions': {'binary': str(browser), 'args': args}}}}
        self.session = self._call('POST', '/session', caps)['sessionId']

    def _call(self, method, path, body=None):
        data = json.dumps(body).encode() if body is not None else None
        req = urllib.request.Request(self.base + path, data=data, method=method,
                                     headers={'Content-Type': 'application/json'})
        try:
            with urllib.request.urlopen(req, timeout=120) as resp:
                return json.loads(resp.read() or b'{}').get('value', {})
        except urllib.error.HTTPError as exc:
            raise RuntimeError(f'{method} {path}: {exc.read().decode(errors="replace")}') from exc

    def cmd(self, method, path, body=None):
        return self._call(method, f'/session/{self.session}{path}', body)

    def get(self, url, allow_net_error=False):
        """Navigates. With allow_net_error, a network error page (which
        chromedriver reports as an error) returns the error text instead."""
        try:
            self.cmd('POST', '/url', {'url': url})
        except RuntimeError as exc:
            if allow_net_error and 'net::ERR_' in str(exc):
                return re.search(r'net::ERR_[A-Z_]+', str(exc)).group(0)
            raise
        return None

    def js(self, script, *args):
        return self.cmd('POST', '/execute/sync', {'script': script, 'args': list(args)})

    def js_async(self, script, *args):
        return self.cmd('POST', '/execute/async', {'script': script, 'args': list(args)})

    def wait(self, script, timeout=20):
        deadline = time.time() + timeout
        while time.time() < deadline:
            value = self.js(script)
            if value:
                return value
            time.sleep(0.25)
        return None

    def quit(self):
        try:
            self.cmd('DELETE', '')
        finally:
            self.proc.terminate()
            self.proc.wait(timeout=30)


def install_test_threat_list(user_data_dir):
    """A signed-update-style installation listing THREAT_HOST."""
    install = Path(user_data_dir) / 'Nadhr Threat Protection'
    (install / 'lists.1').mkdir(parents=True)
    data, _ = listformat.encode([THREAT_HOST])
    (install / 'lists.1' / 'nadhr-test.ntpl').write_bytes(data)
    (install / 'state.json').write_text(json.dumps({
        'targets_version': 1, 'lists_dir': 'lists.1', 'lists': ['nadhr-test.ntpl'],
        'attributions': {'nadhr-test.ntpl': 'Nadhr test list'}}), encoding='utf-8')


# Each test returns (passed, detail).

def test_onboarding(d):
    d.get('chrome://nadhr-welcome/')
    steps = d.wait('return document.querySelectorAll("ol.nadhr-steps li").length')
    heading = d.js('const h = document.querySelector("h1"); return h ? h.textContent : null')
    return steps == 10 and bool(heading), f'{steps} steps, heading {heading!r}'


def test_newtab(d):
    d.get('chrome://newtab/')
    found = d.wait('return !!document.querySelector("main.newtab input#q")')
    origin = d.js('return location.origin')
    return bool(found), f'search box found: {bool(found)}, origin {origin}'


def test_performance(d):
    d.get('chrome://nadhr-performance/')
    rows = d.wait('return document.querySelectorAll(".usage tbody tr").length', timeout=30)
    return bool(rows), f'{rows or 0} processes listed'


# Values of nadhr::Layout and the Chromium prefs each layout writes:
# vertical tabs, home button, forward button.
LAYOUTS = {'classic': 0, 'dynamic': 3, 'compact': 4, 'vertical': 1, 'focus': 2}
LAYOUT_PREFS = {0: [False, True, True], 3: [False, False, True], 4: [False, False, True],
                1: [True, False, True], 2: [True, False, False]}

# Finds an element through open shadow roots (Settings nests them deeply).
DEEP_QUERY = '''
  function deep(root, sel) {
    const hit = root.querySelector(sel);
    if (hit) return hit;
    for (const el of root.querySelectorAll('*')) {
      if (el.shadowRoot) {
        const found = deep(el.shadowRoot, sel);
        if (found) return found;
      }
    }
    return null;
  }
'''

SET_LAYOUT = '''
    const done = arguments[arguments.length - 1];
    (async () => {
      await chrome.settingsPrivate.setPref('nadhr.layout', arguments[0]);
      await new Promise(r => setTimeout(r, arguments[1]));
      const prefs = [];
      for (const k of ['vertical_tabs.enabled', 'browser.show_home_button',
                       'browser.show_forward_button']) {
        prefs.push((await chrome.settingsPrivate.getPref(k)).value);
      }
      done({prefs, w: window.innerWidth, h: window.innerHeight});
    })().catch(e => done(String(e)));'''


def test_settings(d):
    d.get('chrome://settings/')
    cards = d.wait(DEEP_QUERY + '''
        const home = deep(document, 'nadhr-settings-home');
        return home && home.shadowRoot && home.shadowRoot.querySelectorAll('a').length;''',
                   timeout=30)
    title = d.js('return document.title')
    d.get('chrome://settings/appearance')
    gallery = d.wait(DEEP_QUERY + '''
        const p = deep(document, 'nadhr-layout-picker');
        if (!p || !p.shadowRoot) return null;
        const c = p.shadowRoot.querySelector('input:checked');
        return [p.shadowRoot.querySelectorAll('.card').length, c && c.value];''', timeout=30)
    ok = bool(cards) and cards >= 10 and 'Nadhr' in (title or '') and gallery == [5, '4']
    detail = f'home cards {cards}, title {title!r}, gallery (cards, selected) {gallery}'
    if gallery is None:
        detail += '; ' + str(d.js(DEEP_QUERY + '''
            const page = deep(document, 'settings-appearance-page');
            const host = deep(document, '#nadhrLayoutPickerHost');
            return {path: location.pathname,
                    page: !!page, page_visible: !!(page && page.offsetParent),
                    host: !!host, host_children: host ? host.childElementCount : null,
                    defined: !!customElements.get('nadhr-layout-picker'),
                    customize_row: !!deep(document, '#nadhrCustomizeRow')};'''))
    return ok, detail


def test_layouts(d):
    d.get('chrome://settings/appearance')
    d.wait('return !!(window.chrome && chrome.settingsPrivate)')
    default = d.js_async('''
        const done = arguments[arguments.length - 1];
        chrome.settingsPrivate.getPref('nadhr.layout').then(p => done(p.value));''')
    if default != 4:
        return False, f'new profile layout is {default}, expected 4 (Compact)'
    results = []
    for name, layout in LAYOUTS.items():
        state = d.js_async(SET_LAYOUT, layout, 500)
        results.append((name, state if isinstance(state, str) else state['prefs']))
        if not isinstance(state, dict) or state['prefs'] != LAYOUT_PREFS[layout]:
            return False, f'{name}: (vertical tabs, home, forward) = {state}'
    return True, f'default Compact; {results}'


def grab_window(path, rect):
    """Screenshot of a screen rectangle (Windows; the real browser chrome)."""
    x, y, w, h = (int(rect[k]) for k in ('x', 'y', 'width', 'height'))
    script = (
        'Add-Type -AssemblyName System.Drawing;'
        f'$b = New-Object System.Drawing.Bitmap {w},{h};'
        '$g = [System.Drawing.Graphics]::FromImage($b);'
        f'$g.CopyFromScreen({x},{y},0,0,$b.Size);'
        f'$b.Save("{path}", [System.Drawing.Imaging.ImageFormat]::Png)')
    subprocess.run(['powershell', '-NoProfile', '-Command', script], check=False, timeout=60)


def test_layout_ui(chromedriver, browser, shots, lang='en'):
    """Live switching in a real window: the page area tracks the browser chrome."""
    with tempfile.TemporaryDirectory(prefix='nadhr-bt-ui-') as profile:
        d = Driver(chromedriver, browser, profile, [f'--lang={lang}'], headless=False)
        try:
            rect = d.cmd('POST', '/window/rect', {'x': 0, 'y': 0, 'width': 1280, 'height': 800})
            d.get('chrome://settings/appearance')
            d.wait('return !!(window.chrome && chrome.settingsPrivate)')
            sizes = {}
            for name, layout in LAYOUTS.items():
                state = d.js_async(SET_LAYOUT, layout, 1500)
                if not isinstance(state, dict):
                    return False, f'{name}: {state}'
                sizes[name] = (state['w'], state['h'])
                if shots and os.name == 'nt':
                    grab_window(Path(shots) / f'layout-{lang}-{name}.png', rect)
            # Back to Compact: the switch is reversible without a restart.
            again = d.js_async(SET_LAYOUT, LAYOUTS['compact'], 1500)
        finally:
            d.quit()
    h = {k: v[1] for k, v in sizes.items()}
    w = {k: v[0] for k, v in sizes.items()}
    ok = (h['classic'] < h['dynamic'] < h['compact'] and w['vertical'] < w['compact']
          and h['focus'] > h['vertical'] and isinstance(again, dict)
          and (again['w'], again['h']) == sizes['compact'])
    return ok, f'page area (w, h) per layout: {sizes}; back to compact: ' + (
        f"{(again['w'], again['h'])}" if isinstance(again, dict) else str(again))


def test_engine(d, user_data_dir):
    d.get('chrome://nadhr-performance/')
    d.wait('return document.querySelectorAll("input[name=mode]").length === 4')
    d.js('document.querySelector("input[name=mode][value=\\"3\\"]").click()')  # Performance
    time.sleep(2)
    return None  # Checked after quit, from Local State (see main).


def check_engine_local_state(user_data_dir):
    state = json.loads((Path(user_data_dir) / 'Local State').read_text(encoding='utf-8'))
    nadhr = state.get('nadhr', {})
    tuning = state.get('performance_tuning', {}).get('high_efficiency_mode', {})
    ok = (nadhr.get('performance_mode') == 3 and nadhr.get('performance_mode_applied') == 3
          and tuning.get('state', 0) == 0)
    return ok, f'nadhr={nadhr}, memory saver={tuning}'


def test_threat(d):
    # The test hosts do not resolve: the unlisted one ends on a network error
    # page, and the listed one must be stopped by the warning before DNS.
    threat_error = d.get(f'http://{THREAT_HOST}/', allow_net_error=True)
    warned = d.wait('return document.body && document.body.innerText.includes('
                    '"This site may be dangerous")', timeout=15)
    safe_error = d.get(f'http://{SAFE_HOST}/', allow_net_error=True)
    time.sleep(2)
    safe_warned = d.js('return document.body.innerText.includes("This site may be dangerous")')
    return bool(warned) and not safe_warned, (
        f'listed host warned: {bool(warned)} (navigation: {threat_error or "ok"}), '
        f'unlisted host warned: {bool(safe_warned)} (navigation: {safe_error or "ok"})')


def test_arabic(chromedriver, browser):
    with tempfile.TemporaryDirectory(prefix='nadhr-bt-ar-') as profile:
        d = Driver(chromedriver, browser, profile, ['--lang=ar'])
        try:
            d.get('chrome://nadhr-welcome/')
            d.wait('return !!document.querySelector("h1")')
            direction = d.js('return document.documentElement.dir')
            heading = d.js('return document.querySelector("h1").textContent')
        finally:
            d.quit()
    return direction == 'rtl' and 'نظر' in (heading or ''), f'dir={direction}, h1={heading!r}'


def main():
    sys.stdout.reconfigure(encoding='utf-8')  # Arabic details on a cp1252 console.
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('browser', type=Path)
    parser.add_argument('--chromedriver', type=Path)
    parser.add_argument('--screenshots', type=Path,
                        help='save window screenshots of every layout here (Windows)')
    args = parser.parse_args()
    if args.screenshots:
        args.screenshots.mkdir(parents=True, exist_ok=True)
    chromedriver = args.chromedriver or args.browser.with_name(
        'chromedriver.exe' if os.name == 'nt' else 'chromedriver')
    if not chromedriver.exists():
        print(f'FAIL  chromedriver not found at {chromedriver}')
        return 1

    results = []
    with tempfile.TemporaryDirectory(prefix='nadhr-bt-') as profile:
        install_test_threat_list(profile)
        d = Driver(chromedriver, args.browser, profile)
        try:
            for name, test in (('onboarding', test_onboarding), ('newtab', test_newtab),
                               ('performance', test_performance), ('settings', test_settings),
                               ('layouts', test_layouts),
                               ('threat', test_threat)):
                try:
                    results.append((name, *test(d)))
                except Exception as exc:  # pylint: disable=broad-except
                    results.append((name, False, f'error: {exc}'))
            test_engine(d, profile)
        finally:
            d.quit()
        time.sleep(2)  # Local State is written at shutdown.
        try:
            results.append(('engine', *check_engine_local_state(profile)))
        except Exception as exc:  # pylint: disable=broad-except
            results.append(('engine', False, f'error: {exc}'))
    try:
        results.append(('arabic', *test_arabic(chromedriver, args.browser)))
    except Exception as exc:  # pylint: disable=broad-except
        results.append(('arabic', False, f'error: {exc}'))
    for lang in ('en', 'ar'):
        try:
            results.append((f'layout-ui-{lang}',
                            *test_layout_ui(chromedriver, args.browser, args.screenshots, lang)))
        except Exception as exc:  # pylint: disable=broad-except
            results.append((f'layout-ui-{lang}', False, f'error: {exc}'))

    for name, ok, detail in results:
        print(f'{"PASS" if ok else "FAIL"}  {name}: {detail}')
    print('NOTE  screenshot: needs the native context menu; verify by hand.')
    return 0 if all(ok for _, ok, _ in results) else 1


if __name__ == '__main__':
    sys.exit(main())
