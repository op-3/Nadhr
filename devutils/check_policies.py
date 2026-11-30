#!/usr/bin/env python3
# Copyright 2026 The Nadhr Authors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Loads Chromium's policy templates with Nadhr's policies, as the build does.

Fetches components/policy/resources/templates and policy_templates.py at the
pinned tag, applies Nadhr's patch to policies.yaml, adds Nadhr's definitions
from overlay/, and runs Chromium's own loader (the build step that turns the
YAML into the JSON code generation uses). Then checks every Nadhr policy got
its id, a known type, and an existing pref mapping. Needs PyYAML.

    python devutils/check_policies.py
"""

import io
import json
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
from pathlib import Path

import gitiles

ROOT = Path(__file__).resolve().parent.parent
TEMPLATES = 'components/policy/resources/templates'
NADHR_DIR = ROOT / 'overlay' / TEMPLATES / 'policy_definitions' / 'NadhrBrowser'
PATCH = ROOT / 'patches' / 'nadhr' / 'policy' / 'nadhr-policies.patch'
CACHE = ROOT / 'devutils' / '.cache' / 'policy_templates.tar.gz'


def main():
    if not CACHE.exists():
        CACHE.parent.mkdir(parents=True, exist_ok=True)
        CACHE.write_bytes(gitiles.fetch_archive(TEMPLATES))
    with tempfile.TemporaryDirectory(prefix='nadhr-policy-') as tmp:
        src = Path(tmp) / 'src'
        templates = src / TEMPLATES
        templates.mkdir(parents=True)
        tarfile.open(fileobj=io.BytesIO(CACHE.read_bytes())).extractall(templates, filter='data')
        loader = src / 'components/policy/resources/policy_templates.py'
        loader.write_bytes(gitiles.fetch_file('components/policy/resources/policy_templates.py'))
        res = subprocess.run(['git', '-c', 'core.autocrlf=false', 'apply',
                              f'--include={TEMPLATES}/policies.yaml', str(PATCH)],
                             cwd=src, capture_output=True, text=True, check=False)
        if res.returncode:
            print('policies.yaml patch does not apply:\n' + res.stderr)
            return 1
        shutil.copytree(NADHR_DIR, templates / 'policy_definitions' / NADHR_DIR.name)
        out = Path(tmp) / 'policy_templates.json'
        res = subprocess.run([sys.executable, str(loader), '--dest', str(out)],
                             capture_output=True, text=True, check=False)
        if res.returncode:
            print('Chromium policy loader failed:\n' + res.stdout + res.stderr)
            return 1
        data = json.loads(out.read_text(encoding='utf-8'))

    policies = {p['name']: p for p in data['policy_definitions'] if p.get('type') != 'group'}
    mapping = PATCH.read_text(encoding='utf-8')
    errors = []
    names = sorted(p.stem for p in NADHR_DIR.glob('*.yaml') if not p.name.startswith('.'))
    for name in names:
        policy = policies.get(name)
        if policy is None:
            errors.append(f'{name}: not loaded')
            continue
        if not policy.get('id') or policy['id'] < 1497:
            errors.append(f'{name}: id {policy.get("id")} (Nadhr ids start at 1497)')
        if policy['type'] not in ('main', 'list', 'int-enum', 'string', 'dict'):
            errors.append(f'{name}: unexpected type {policy["type"]}')
        if not re.search(rf'key::k{name},', mapping):
            errors.append(f'{name}: no pref mapping in kSimplePolicyMap')
    ids = [p['id'] for p in policies.values() if 'id' in p]
    if len(ids) != len(set(ids)):
        errors.append('duplicate policy ids')
    for error in errors:
        print('ERROR  ' + error)
    print(f'{len(policies)} policies loaded by Chromium\'s loader; '
          f'{len(names)} Nadhr policies checked, {len(errors)} errors')
    return 1 if errors else 0


if __name__ == '__main__':
    sys.exit(main())
