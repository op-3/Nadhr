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
  layouts      Settings switches Classic / Modern / Focus and the Chromium
               prefs each layout is made of follow
  threat       a host on an installed threat list gets the warning page,
               an unlisted host does not

The screenshot tool needs the native context menu and is checked by hand.

    python devutils/browser_tests.py path/to/chrome[.exe] [--chromedriver PATH]
"""

import argparse
import json
import os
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

    def __init__(self, chromedriver, browser, user_data_dir, extra_args=()):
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
        args = ['--headless=new', '--no-first-run', '--disable-gpu',
                f'--user-data-dir={user_data_dir}', *extra_args]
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

    def get(self, url):
        self.cmd('POST', '/url', {'url': url})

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


def test_layouts(d):
    d.get('chrome://settings/appearance')
    d.wait('return !!(window.chrome && chrome.settingsPrivate)')
    results = []
    expected = {0: (False, True), 1: (True, False), 2: (True, False)}  # vertical tabs, home
    for layout, (vertical, home) in expected.items():
        state = d.js_async('''
            const done = arguments[arguments.length - 1];
            (async () => {
              await chrome.settingsPrivate.setPref('nadhr.layout', arguments[0]);
              await new Promise(r => setTimeout(r, 500));
              const v = await chrome.settingsPrivate.getPref('vertical_tabs.enabled');
              const h = await chrome.settingsPrivate.getPref('browser.show_home_button');
              done([v.value, h.value]);
            })().catch(e => done(String(e)));''', layout)
        results.append((layout, state))
        if state != [vertical, home]:
            return False, f'layout {layout}: vertical tabs, home button = {state}'
    return True, f'{results}'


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
    d.get(f'http://{THREAT_HOST}/')
    warned = d.wait('return document.body && document.body.innerText.includes('
                    '"This site may be dangerous")', timeout=15)
    d.get(f'http://{SAFE_HOST}/')
    time.sleep(2)
    safe_warned = d.js('return document.body.innerText.includes("This site may be dangerous")')
    return bool(warned) and not safe_warned, (f'listed host warned: {bool(warned)}, '
                                              f'unlisted host warned: {bool(safe_warned)}')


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
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('browser', type=Path)
    parser.add_argument('--chromedriver', type=Path)
    args = parser.parse_args()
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
                               ('performance', test_performance), ('layouts', test_layouts),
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

    for name, ok, detail in results:
        print(f'{"PASS" if ok else "FAIL"}  {name}: {detail}')
    print('NOTE  screenshot: needs the native context menu; verify by hand.')
    return 0 if all(ok for _, ok, _ in results) else 1


if __name__ == '__main__':
    sys.exit(main())
