#!/usr/bin/env python3
# Copyright 2026 The Nadhr Authors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Builds Nadhr's GRIT files with GRIT itself, as the Chromium build does.

Runs `grit build` on overlay/chrome/app/nadhr_strings.grd (every locale pak)
and overlay/chrome/browser/resources/nadhr/nadhr_webui_resources.grd from an
unrelated working directory, like ninja (which runs it from out/Default), so
path and format errors show up here instead of hours into a build.

    python devutils/check_grit_builds.py
"""

import subprocess
import sys
import tempfile
from pathlib import Path

from generate_strings import CACHE, tclib

ROOT = Path(__file__).resolve().parent.parent
GRDS = {
    ROOT / 'overlay/chrome/app/nadhr_strings.grd': 'nadhr_strings_ar.pak',
    ROOT / 'overlay/chrome/browser/resources/nadhr/nadhr_webui_resources.grd':
        'nadhr_webui_resources.pak',
}


def main():
    tclib()  # fetches tools/grit at the pinned tag into the cache
    failures = 0
    for grd, expected in GRDS.items():
        with tempfile.TemporaryDirectory(prefix='nadhr-grit-') as tmp:
            res = subprocess.run([sys.executable, str(CACHE / 'grit.py'), '-i', str(grd),
                                  'build', '-o', 'out'], cwd=tmp, capture_output=True,
                                 text=True, check=False)
            ok = res.returncode == 0 and (Path(tmp) / 'out' / expected).is_file()
            print(f'{"OK  " if ok else "FAIL"}  {grd.relative_to(ROOT)}')
            if not ok:
                print(res.stdout[-2000:] + res.stderr[-4000:])
                failures += 1
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main())
