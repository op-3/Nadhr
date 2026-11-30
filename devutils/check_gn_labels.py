#!/usr/bin/env python3
# Copyright 2026 The Nadhr Authors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Checks that every GN label Nadhr adds refers to a target that exists.

A wrong label makes `gn gen` fail at the very start of a build. This reads the
labels in overlay/**/BUILD.gn and in the '+' lines of Nadhr patches, and
checks each against the BUILD.gn at the pinned Chromium tag (or Nadhr's
overlay, for Nadhr's own targets). It cannot see targets created by templates
with computed names; those are reported as "unverified", not failures.

    python devutils/check_gn_labels.py
"""

import re
import sys
from pathlib import Path

import gitiles

ROOT = Path(__file__).resolve().parent.parent
OVERLAY = ROOT / 'overlay'
LABEL = re.compile(r'"(//[A-Za-z0-9_./+-]*)(?::([A-Za-z0-9_+-]+))?"')
TARGET = re.compile(r'^\s*(?:[a-z_]+)\(\s*"([^"]+)"\s*\)', re.M)

_cache = {}


def patch_additions(rel):
    """Lines Nadhr's patches add to `rel` (they may define new targets)."""
    added, current = [], None
    for patch in (ROOT / 'patches').rglob('*.patch'):
        for line in patch.read_text(encoding='utf-8').splitlines():
            if line.startswith('+++ '):
                current = line[4:].split('\t')[0].strip().removeprefix('b/')
            elif current == rel and line.startswith('+'):
                added.append(line[1:])
    return '\n'.join(added)


def build_file(directory):
    if directory not in _cache:
        rel = f'{directory}/BUILD.gn' if directory else 'BUILD.gn'
        overlay = OVERLAY / rel
        if overlay.is_file():
            text = overlay.read_text(encoding='utf-8')
        else:
            data = gitiles.fetch_file(rel)
            text = data.decode('utf-8') if data is not None else None
        extra = patch_additions(rel)
        if extra:
            text = (text or '') + '\n' + extra
        _cache[directory] = text
    return _cache[directory]


def added_labels():
    labels = set()
    for path in OVERLAY.rglob('BUILD.gn'):
        labels |= {(m.group(1), m.group(2)) for m in LABEL.finditer(path.read_text('utf-8'))}
    for patch in (ROOT / 'patches').rglob('*.patch'):
        in_gn = False
        for line in patch.read_text(encoding='utf-8').splitlines():
            if line.startswith('+++ '):
                in_gn = line.endswith(('.gn', '.gni'))
            elif in_gn and line.startswith('+'):
                labels |= {(m.group(1), m.group(2)) for m in LABEL.finditer(line)}
    return labels


def main():
    failures = unverified = 0
    for path, name in sorted(added_labels(), key=lambda l: (l[0], l[1] or '')):
        directory = path[2:].rstrip('/')
        if '.' in directory.rsplit('/', 1)[-1]:
            continue  # a source file such as //chrome/x/y.cc, not a target
        target = name or directory.rsplit('/', 1)[-1]
        text = build_file(directory)
        label = f'//{directory}' + (f':{name}' if name else '')
        if text is None:
            print(f'MISSING  {label}: no BUILD.gn')
            failures += 1
        elif target in TARGET.findall(text):
            continue
        elif f'"{target}"' in text or '${target_name}' in text or 'template(' in text:
            print(f'unverified  {label}')
            unverified += 1
        else:
            print(f'MISSING  {label}: no target "{target}"')
            failures += 1
    print(f'{failures} missing, {unverified} unverified')
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main())
