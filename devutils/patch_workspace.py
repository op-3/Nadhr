#!/usr/bin/env python3
# Copyright 2026 The Nadhr Authors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Workspace for writing a Nadhr patch against exactly what the build sees.

    python devutils/patch_workspace.py fetch WORKDIR path/in/src ...
        Writes WORKDIR/a/<path> = pristine file at the pinned tag with every
        earlier patch applied (ungoogled-chromium, the platform layer, and
        Nadhr patches already in patches/series, or only those before
        --before PATCH when regenerating it), and copies it to WORKDIR/b/.
    (edit WORKDIR/b/... with a script)
    python devutils/patch_workspace.py diff WORKDIR patches/nadhr/area/name.patch "why"
        Writes the unified diff a -> b with a "# why" header.

Then add the patch to patches/series and run validate_patches.py --remote.
"""

import argparse
import difflib
import subprocess
import sys
import tempfile
from pathlib import Path

import gitiles
from validate_patches import LAYERS, ROOT, read_series, touched_files


def fetch(workdir, paths, platform, before=None):
    a, b = workdir / 'a', workdir / 'b'
    with tempfile.TemporaryDirectory(prefix='nadhr-ws-') as tmp:
        tree = Path(tmp)
        for rel in paths:
            data = gitiles.fetch_file(rel)
            if data is None:
                print(f'{rel}: not upstream (a new file belongs in overlay/)', file=sys.stderr)
                return 1
            (tree / rel).parent.mkdir(parents=True, exist_ok=True)
            (tree / rel).write_bytes(data)
        for layer in LAYERS[platform]:
            for rel in read_series(layer):
                if layer == LAYERS[platform][-1] and rel == before:
                    break  # regenerating this patch: its base is everything before it
                hit = touched_files(layer / rel) & set(paths)
                if not hit:
                    continue
                res = subprocess.run(
                    ['git', '-c', 'core.autocrlf=false', 'apply', *[f'--include={p}' for p in hit],
                     '-'], cwd=tree, input=(layer / rel).read_bytes().replace(b'\r\n', b'\n'),
                    capture_output=True, check=False)
                status = 'applied' if res.returncode == 0 else 'FAILED'
                print(f'{status}: {layer.relative_to(ROOT)}/{rel}')
                if res.returncode:
                    print(res.stderr.decode(errors='replace'), file=sys.stderr)
                    return 1
        for rel in paths:
            for side in (a, b):
                (side / rel).parent.mkdir(parents=True, exist_ok=True)
                (side / rel).write_bytes((tree / rel).read_bytes())
    print(f'Edit files under {b}, then run: diff {workdir} <patch> "<why>"')
    return 0


def diff(workdir, patch, why):
    a, b = workdir / 'a', workdir / 'b'
    out = [f'# {line}'.rstrip() + '\n' for line in why.strip().splitlines()] + ['\n']
    changed = 0
    for path in sorted(p for p in b.rglob('*') if p.is_file()):
        rel = path.relative_to(b).as_posix()
        before = (a / rel).read_text(encoding='utf-8').splitlines(True)
        after = path.read_text(encoding='utf-8').splitlines(True)
        hunks = list(difflib.unified_diff(before, after, f'a/{rel}', f'b/{rel}', n=3))
        if hunks:
            changed += 1
            out += [h if h.endswith('\n') else h + '\n\\ No newline at end of file\n'
                    for h in hunks]
    if not changed:
        print('no changes', file=sys.stderr)
        return 1
    patch.parent.mkdir(parents=True, exist_ok=True)
    patch.write_text(''.join(out), encoding='utf-8', newline='\n')
    print(f'wrote {patch} ({changed} files)')
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest='cmd', required=True)
    f = sub.add_parser('fetch')
    f.add_argument('workdir', type=Path)
    f.add_argument('paths', nargs='+')
    f.add_argument('--platform', default='windows', choices=sorted(LAYERS))
    f.add_argument('--before', metavar='SERIES_ENTRY',
                   help='Regenerating an existing patch (e.g. nadhr/layout/x.patch): '
                        'apply only the Nadhr patches listed before it')
    d = sub.add_parser('diff')
    d.add_argument('workdir', type=Path)
    d.add_argument('patch', type=Path)
    d.add_argument('why')
    args = parser.parse_args()
    if args.cmd == 'fetch':
        return fetch(args.workdir, args.paths, args.platform, args.before)
    return diff(args.workdir, args.patch, args.why)


if __name__ == '__main__':
    sys.exit(main())
