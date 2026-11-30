#!/usr/bin/env python3
# Copyright 2026 The Nadhr Authors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Launch smoke test for a built Nadhr binary.

Runs the real browser and checks that it:
  1. starts, loads a page over HTTP and executes JavaScript (headless, fresh profile),
  2. is branded Nadhr (Windows version resource),
  3. optionally, blocks ads with the built-in uBlock Origin (--expect-content-blocking),
  4. optionally, keeps its default profile in its own directory, separate from
     Chromium's (--check-default-profile; writes to %LOCALAPPDATA%),
  5. optionally, applies enterprise policy to the built-in uBlock Origin
     (--check-ublock-policies; writes HKLM\\SOFTWARE\\Policies\\Nadhr).
Options 4 and 5 change the machine, so use them only on disposable CI runners.
Prints a transcript to use as test evidence. Exits non-zero on any failure.
"""

import argparse
import http.server
import json
import os
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

UBLOCK_ID = 'mhmkochafbhohfaebfieaalahinnplkb'
POLICY_KEY = r'SOFTWARE\Policies\Nadhr'

JS_PAGE = (b'<!doctype html><title>pending</title>'
           b'<script>document.title = "nadhr-js-" + (6 * 7);</script>')

# The slow image keeps the load event (and so --dump-dom) open in real time.
# The late requests are made after uBlock Origin has had time to start; the
# banner path matches EasyList's generic "/banner_ads/*$~xmlhttprequest" rule,
# which ships inside the uBlock Origin package (works offline). /managed_ad/
# is blocked only by the filter that the managed-storage policy test adds.
BLOCK_PAGE = (b'<!doctype html><title>blocking</title>'
              b'<script>setTimeout(function () {'
              b'  new Image().src = "/banner_ads/late.gif";'
              b'  new Image().src = "/managed_ad/late.gif";'
              b'  new Image().src = "/ok/late.gif";'
              b'}, 8000);</script>'
              b'<img src="/slow.gif">')
SLOW_SECONDS = 12
GIF = (b'GIF89a\x01\x00\x01\x00\x80\x00\x00\x00\x00\x00\xff\xff\xff!\xf9\x04\x01\x00'
       b'\x00\x00\x00,\x00\x00\x00\x00\x01\x00\x01\x00\x00\x02\x02D\x01\x00;')


class _Handler(http.server.BaseHTTPRequestHandler):
    requested = []

    def do_GET(self):  # pylint: disable=invalid-name
        _Handler.requested.append(self.path)
        if self.path == '/block':
            body, ctype = BLOCK_PAGE, 'text/html'
        elif self.path.endswith('.gif'):
            if self.path == '/slow.gif':
                time.sleep(SLOW_SECONDS)
            body, ctype = GIF, 'image/gif'
        else:
            body, ctype = JS_PAGE, 'text/html'
        self.send_response(200)
        self.send_header('Content-Type', ctype)
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *args):
        pass


def dump_dom(browser, url, profile):
    cmd = [str(browser), '--headless', '--disable-gpu', '--no-first-run',
           f'--user-data-dir={profile}', '--dump-dom', url]
    res = subprocess.run(cmd, capture_output=True, text=True, timeout=180, check=False)
    return res.returncode, res.stdout


def blocking_run(browser, base):
    """Loads the blocking page in a fresh profile; returns (exit code, paths requested)."""
    with tempfile.TemporaryDirectory(prefix='nadhr-smoke-') as profile:
        _Handler.requested.clear()
        code, _ = dump_dom(browser, base + '/block', profile)
        return code, list(_Handler.requested)


def launch_default_profile(browser, marker, timeout=90):
    """Starts the browser with its default profile and waits for `marker` to exist.

    Not headless: headless mode always uses a temporary profile, so it never
    reveals where the default profile goes."""
    proc = subprocess.Popen([str(browser), '--no-first-run', '--no-default-browser-check',
                             'about:blank'])
    deadline = time.monotonic() + timeout
    while not marker.exists() and proc.poll() is None and time.monotonic() < deadline:
        time.sleep(1)
    early_exit = proc.poll()
    if sys.platform == 'win32':
        subprocess.run(['taskkill', '/T', '/F', '/PID', str(proc.pid)],
                       capture_output=True, check=False)
    else:
        proc.kill()
    proc.wait(timeout=60)
    time.sleep(2)  # let child processes finish writing before the Chromium-dir check
    return 0 if early_exit is None else early_exit


LINUX_POLICY_FILE = Path('/etc/nadhr/policies/managed/nadhr-smoke-test.json')
_linux_policies = {}


def _linux_set(subkey, name, value):
    """Registry-style (subkey, value name, value) to Linux JSON policy.

    '' + name: a top-level policy (JSON text is parsed); one subkey + numbered
    names: a list policy; 3rdparty\\...\\policy\\a\\b: nested extension policy
    (the Windows-only "policy" level is dropped)."""
    parts = [x for x in subkey.split('\\') if x]
    if not parts:
        try:
            _linux_policies[name] = json.loads(value)
        except ValueError:
            _linux_policies[name] = value
        return
    if parts[0] == '3rdparty':
        parts = [x for x in parts if x != 'policy']
    node = _linux_policies
    for part in parts[:-1]:
        node = node.setdefault(part, {})
    if name.isdigit():
        node.setdefault(parts[-1], []).append(value)
    else:
        node.setdefault(parts[-1], {})[name] = value


def _linux_write():
    subprocess.run(['sudo', 'mkdir', '-p', str(LINUX_POLICY_FILE.parent)], check=True)
    subprocess.run(['sudo', 'tee', str(LINUX_POLICY_FILE)], input=json.dumps(_linux_policies),
                   text=True, capture_output=True, check=True)


def write_policy(subkey, name, value):
    if sys.platform != 'win32':
        _linux_set(subkey, name, value)
        _linux_write()
        return
    import winreg  # pylint: disable=import-outside-toplevel
    with winreg.CreateKeyEx(winreg.HKEY_LOCAL_MACHINE, POLICY_KEY + subkey, 0,
                            winreg.KEY_WRITE) as key:
        winreg.SetValueEx(key, name, 0, winreg.REG_SZ, value)


def clear_policies():
    if sys.platform != 'win32':
        _linux_policies.clear()
        subprocess.run(['sudo', 'rm', '-f', str(LINUX_POLICY_FILE)], check=False)
        return
    subprocess.run(['reg', 'delete', 'HKLM\\' + POLICY_KEY, '/f'],
                   capture_output=True, check=False)


# (description, policy values, paths that must be blocked, paths that must load).
# Lists and dictionaries use Chromium's registry encoding: a subkey, with list
# items as values named 1, 2, ...
UBLOCK_POLICY_CASES = [
    ('"*" in ExtensionInstallBlocklist leaves the built-in uBlock Origin on',
     [(r'\ExtensionInstallBlocklist', '1', '*')],
     ['/banner_ads/late.gif'], ['/ok/late.gif']),
    ('its ID in ExtensionInstallBlocklist turns it off',
     [(r'\ExtensionInstallBlocklist', '1', UBLOCK_ID)],
     [], ['/banner_ads/late.gif', '/ok/late.gif']),
    ('ExtensionSettings "installation_mode": "blocked" turns it off',
     [('', 'ExtensionSettings', json.dumps({UBLOCK_ID: {'installation_mode': 'blocked'}}))],
     [], ['/banner_ads/late.gif', '/ok/late.gif']),
    # Chromium exempts component extensions from runtime_blocked_hosts; Nadhr's
    # restrict-component-privileges patch removes that exemption for uBlock Origin.
    ('runtime_blocked_hosts keeps it (an ordinary extension) off a policy-blocked host',
     [('', 'ExtensionSettings', json.dumps({'*': {'runtime_blocked_hosts': ['*://127.0.0.1']}}))],
     [], ['/banner_ads/late.gif', '/ok/late.gif']),
    ('managed storage (toOverwrite.filters) adds an admin filter',
     [(rf'\3rdparty\extensions\{UBLOCK_ID}\policy\toOverwrite\filters', '1', '/managed_ad/*')],
     ['/managed_ad/late.gif', '/banner_ads/late.gif'], ['/ok/late.gif']),
]


def check_ublock_policies(browser, base, checks):
    for name, values, blocked, allowed in UBLOCK_POLICY_CASES:
        clear_policies()
        for subkey, value_name, value in values:
            write_policy(subkey, value_name, value)
        try:
            code, seen = blocking_run(browser, base)
        finally:
            clear_policies()
        print(f'--- policy: {name} ---\n{json.dumps(values)}\nrequested: {seen}')
        ok = (all(p not in seen for p in blocked) and all(p in seen for p in allowed))
        checks.append((f'policy: {name}', ok, code))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('browser', type=Path, help='Path to the browser executable')
    parser.add_argument('--expect-content-blocking', action='store_true',
                        help='Require the built-in uBlock Origin to block a known ad URL')
    parser.add_argument('--check-default-profile', action='store_true',
                        help='Launch with the default profile (CI only: writes to the user profile)')
    parser.add_argument('--check-ublock-policies', action='store_true',
                        help='Test enterprise policy for uBlock Origin (CI only: writes machine policy)')
    args = parser.parse_args()

    server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), _Handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    base = f'http://127.0.0.1:{server.server_address[1]}'

    checks = []
    with tempfile.TemporaryDirectory(prefix='nadhr-smoke-') as profile:
        code, dom = dump_dom(args.browser, base + '/', profile)
        checks.append(('page loads and runs JavaScript',
                       code == 0 and '<title>nadhr-js-42</title>' in dom, code))

    if args.expect_content_blocking:
        code, seen = blocking_run(args.browser, base)
        print('--- requests seen by the test server ---\n' + '\n'.join(seen))
        control = '/ok/late.gif' in seen
        checks.append(('late control request reached the server (test is conclusive)',
                       control, code))
        checks.append(('built-in uBlock Origin blocked /banner_ads/late.gif',
                       control and '/banner_ads/late.gif' not in seen, code))
        checks.append(('/managed_ad/ loads when no policy adds a filter (control)',
                       '/managed_ad/late.gif' in seen, code))

    if args.check_ublock_policies:
        check_ublock_policies(args.browser, base, checks)
    server.shutdown()

    if sys.platform == 'win32':
        # The version resource is generated from chrome/app/theme/chromium/BRANDING.
        info = subprocess.run(
            ['powershell', '-NoProfile', '-Command',
             f'(Get-Item -LiteralPath "{args.browser}").VersionInfo | '
             'Format-List ProductName,CompanyName,ProductVersion,LegalCopyright'],
            capture_output=True, text=True, check=False).stdout
        print('--- executable version resource ---\n' + info.strip())
        checks.append(('executable is branded Nadhr', 'ProductName    : Nadhr' in info, 0))

        if args.check_default_profile:
            local = Path(os.environ['LOCALAPPDATA'])
            chromium_existed = (local / 'Chromium').exists()
            nadhr_dir = local / 'Nadhr' / 'User Data'
            code = launch_default_profile(args.browser, nadhr_dir / 'Default')
            print(f'--- default profile ---\n{nadhr_dir} exists: {nadhr_dir.exists()}'
                  f'\n{local / "Chromium"} existed before: {chromium_existed}, '
                  f'exists now: {(local / "Chromium").exists()}')
            checks.append(('default profile is in %LOCALAPPDATA%\\Nadhr\\User Data',
                           (nadhr_dir / 'Default').exists(), code))
            checks.append(('no Chromium profile directory was created',
                           chromium_existed or not (local / 'Chromium').exists(), code))

    if sys.platform.startswith('linux') and args.check_default_profile:
        config = Path(os.environ.get('XDG_CONFIG_HOME', Path.home() / '.config'))
        chromium_existed = (config / 'chromium').exists()
        code = launch_default_profile(args.browser, config / 'nadhr' / 'Default')
        print(f'--- default profile ---\n{config / "nadhr"} exists: {(config / "nadhr").exists()}')
        checks.append(('default profile is in ~/.config/nadhr',
                       (config / 'nadhr' / 'Default').exists(), code))
        checks.append(('no Chromium profile directory was created',
                       chromium_existed or not (config / 'chromium').exists(), code))

    for name, ok, code in checks:
        print(f'{"PASS" if ok else "FAIL"}  {name} (exit {code})')
    return 0 if all(ok for _, ok, _ in checks) else 1


if __name__ == '__main__':
    sys.exit(main())
