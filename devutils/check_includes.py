#!/usr/bin/env python3
# Copyright 2026 The Nadhr Authors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Checks that every header Nadhr's C++ includes exists.

Reads the #include "..." lines of overlay/**/*.{h,cc,mm} and of the '+' lines
of Nadhr patches to C++ files, and checks each header exists in the overlay,
is created by a Nadhr patch, or exists at the pinned Chromium tag. Headers
generated at build time (grit, mojom, buildflags) are listed as generated and
checked only for a known generator.

    python devutils/check_includes.py
"""

import re
import sys
from pathlib import Path

import gitiles

ROOT = Path(__file__).resolve().parent.parent
OVERLAY = ROOT / 'overlay'
INCLUDE = re.compile(r'^\s*#\s*include\s+"([^"]+)"', re.M)
CPP = ('.h', '.cc', '.mm', '.cpp')
GENERATED = (re.compile(r'(^|/)grit/'), re.compile(r'\.mojom[-a-z]*\.h$'),
             re.compile(r'buildflags\.h$'), re.compile(r'_jni\.h$'),
             re.compile(r'\.pb\.h$'),
             # aggregate_vector_icons output (components/vector_icons/BUILD.gn).
             re.compile(r'(^|/)vector_icons/vector_icons\.h$'))

# Separate repositories pulled in by DEPS: not visible in chromium/src gitiles.
EXTERNAL = ('third_party/skia/', 'v8/', 'third_party/webrtc/', 'third_party/boringssl/src/',
            'third_party/angle/', 'third_party/dawn/', 'third_party/devtools-frontend/src/')


def patch_created_and_includes():
    created, includes = set(), set()
    for patch in (ROOT / 'patches').rglob('*.patch'):
        current, new_file = None, False
        for line in patch.read_text(encoding='utf-8').splitlines():
            if line.startswith('--- '):
                new_file = line.startswith('--- /dev/null')
            elif line.startswith('+++ '):
                current = line[4:].split('\t')[0].strip().removeprefix('b/')
                if new_file:
                    created.add(current)
            elif current and current.endswith(CPP) and line.startswith('+'):
                m = INCLUDE.match(line[1:])
                if m:
                    includes.add((m.group(1), f'{patch.relative_to(ROOT)}'))
    return created, includes


def main():
    created, includes = patch_created_and_includes()
    for path in OVERLAY.rglob('*'):
        if path.suffix in CPP:
            for m in INCLUDE.finditer(path.read_text(encoding='utf-8')):
                includes.add((m.group(1), str(path.relative_to(ROOT))))
    listings = {}
    missing = generated = external = 0
    for header, where in sorted(includes):
        if (OVERLAY / header).is_file() or header in created:
            continue
        if any(p.search(header) for p in GENERATED):
            generated += 1
            continue
        if header.startswith(EXTERNAL):
            external += 1
            continue
        directory, name = header.rsplit('/', 1) if '/' in header else ('', header)
        if directory not in listings:
            listings[directory] = gitiles.list_dir(directory) or set()
        if name not in listings[directory]:
            print(f'MISSING  {header}  (included from {where})')
            missing += 1
    print(f'{len(includes)} includes checked, {generated} generated, '
          f'{external} in DEPS repositories (not checked), {missing} missing')
    return 1 if missing else 0


if __name__ == '__main__':
    sys.exit(main())
