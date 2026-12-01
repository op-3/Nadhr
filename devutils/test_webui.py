#!/usr/bin/env python3
# Copyright 2026 The Nadhr Authors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Runs Nadhr's WebUI pages in a real (headless) browser, without a Nadhr build.

Each page's own code (overlay/chrome/browser/resources/nadhr/...) is loaded by
a harness in devutils/webui_test/ with a fake browser proxy and the real
strings from resources/strings/nadhr_strings.json, in English and Arabic. A
page fails if it throws, reads a missing string, or never finishes rendering.
Screenshots are written for visual review.

    python devutils/test_webui.py [--browser PATH] [--out DIR]

The browser can be any Chromium-based one (Edge, Chrome, or a Nadhr build).
"""

import argparse
import functools
import http.server
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# (harness page, steps): each step is rendered separately.
PAGES = {
    'onboarding': range(10),
    'newtab': range(4),
    'performance': range(2),
    'layouts': range(2),
    'customize': range(4),
}
LANGS = ('en', 'ar')

CANDIDATES = [
    os.environ.get('NADHR_TEST_BROWSER', ''),
    r'C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe',
    r'C:\Program Files\Google\Chrome\Application\chrome.exe',
    '/usr/bin/google-chrome', '/usr/bin/chromium', '/usr/bin/chromium-browser',
    '/usr/bin/microsoft-edge',
]


class _Handler(http.server.SimpleHTTPRequestHandler):
    # Windows may map .js to text/plain from the registry; modules need JS.
    extensions_map = {**http.server.SimpleHTTPRequestHandler.extensions_map,
                      '.js': 'text/javascript', '.mjs': 'text/javascript',
                      '.css': 'text/css', '.json': 'application/json'}

    def log_message(self, *args):
        pass


def find_browser(explicit):
    for path in [explicit or ''] + CANDIDATES:
        if path and Path(path).is_file():
            return path
    found = shutil.which('chromium') or shutil.which('google-chrome')
    if not found:
        raise SystemExit('No Chromium-based browser found; pass --browser.')
    return found


def run(browser, url, profile, extra):
    cmd = [browser, '--headless', '--disable-gpu', '--no-first-run',
           f'--user-data-dir={profile}', '--virtual-time-budget=10000',
           '--window-size=1000,820', *extra, url]
    return subprocess.run(cmd, capture_output=True, text=True, timeout=120, check=False)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--browser')
    parser.add_argument('--out', type=Path, default=ROOT / 'devutils' / '.cache' / 'webui_shots')
    args = parser.parse_args()
    browser = find_browser(args.browser)
    args.out.mkdir(parents=True, exist_ok=True)

    server = http.server.ThreadingHTTPServer(
        ('127.0.0.1', 0), functools.partial(_Handler, directory=str(ROOT)))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    base = f'http://127.0.0.1:{server.server_address[1]}/devutils/webui_test'

    failures = 0
    with tempfile.TemporaryDirectory(prefix='nadhr-webui-') as profile:
        for page, steps in PAGES.items():
            for lang in LANGS:
                for step in steps:
                    url = f'{base}/{page}.html?lang={lang}&step={step}'
                    res = run(browser, url, profile, ['--dump-dom'])
                    match = re.search(r'<pre id="test-result" hidden="">(.*?)</pre>',
                                      res.stdout, re.S)
                    result = json.loads(match.group(1).replace('&quot;', '"')
                                        .replace('&amp;', '&')) if match else None
                    ok = bool(result) and not result['errors']
                    shot = args.out / f'{page}-{lang}-{step}.png'
                    run(browser, url, profile, [f'--screenshot={shot}'])
                    label = result['step'] if result else '?'
                    print(f'{"PASS" if ok else "FAIL"}  {page} {lang} step {step} ({label})'
                          + ('' if ok else f': {result["errors"] if result else "did not finish"}'))
                    failures += not ok
    server.shutdown()
    print(f'Screenshots: {args.out}')
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main())
