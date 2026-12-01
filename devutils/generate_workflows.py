#!/usr/bin/env python3
# Copyright 2026 The Nadhr Authors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Generates the chained Windows build workflows.

GitHub Actions has no loops, and a Chromium build needs several 6-hour jobs,
so the stage jobs are generated here instead of being edited by hand:

    python devutils/generate_workflows.py   # rewrites build-*.yml and smoke.yml
"""

from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
WORKFLOWS = ROOT / '.github' / 'workflows'

def smoke_steps(exe, condition=''):
    """Launch smoke test, plus evidence upload. `condition` gates both steps."""
    gate = f'        if: {condition}\n' if condition else ''
    upload_if = f'always() && {condition}' if condition else 'always()'
    return f'''      - name: Launch smoke test
{gate}        shell: pwsh
        run: |
          # The runner is disposable: the checks may write to LOCALAPPDATA and HKLM policies.
          $extra = @('--check-default-profile')
          if (Select-String -Quiet -Pattern '^nadhr/ublock/' -Path patches/series) {{
            $extra += '--expect-content-blocking', '--check-ublock-policies'
          }}
          python devutils/smoke_test.py "{exe}" @extra | Tee-Object smoke-test.txt
          exit $LASTEXITCODE
      - name: Nadhr feature tests (onboarding, Arabic, New Tab, Settings, layouts, performance, threat protection)
{gate}        shell: pwsh
        run: |
          python devutils/browser_tests.py "{exe}" --screenshots layout-screenshots | Tee-Object browser-tests.txt
          exit $LASTEXITCODE
      - uses: actions/upload-artifact@v7
        if: {upload_if}
        with:
          name: smoke-test-evidence
          path: |
            smoke-test.txt
            browser-tests.txt
            layout-screenshots
'''


SMOKE = smoke_steps(r'C:\nadhr\build\src\out\Default\chrome.exe',
                    "steps.stage.outputs.built_here == 'true'")

RESTORE_DEV_TREE = '''      - name: Restore the latest dev tree from main
        if: ${{ !inputs.seed }}
        shell: pwsh
        env:
          GH_TOKEN: ${{ github.token }}
          GITHUB_ACTIONS: ''
        run: |
          # The tree is published as soon as main's build compiles, even if a later
          # check in that run fails, so take the newest one rather than the newest green run.
          $id = gh api "repos/$env:GITHUB_REPOSITORY/actions/artifacts?name=dev-tree&per_page=20" `
                --jq '[.artifacts[] | select(.expired | not) | select(.workflow_run.head_branch == "main")][0].workflow_run.id'
          if (-not $id) { throw 'No dev tree from main (they expire after 7 days): run build-dev with seed=true on main first.' }
          Write-Host "Restoring dev tree from run $id"
          $t = Get-Date
          gh run download $id -R $env:GITHUB_REPOSITORY -n dev-tree -D C:\\nadhr\\build
          Write-Host ("[timing] download dev tree: {0:N1} min" -f ((Get-Date) - $t).TotalMinutes)
          $archive = Get-ChildItem C:\\nadhr\\build -Filter 'dev-tree.*' | Select-Object -First 1
          node -e "import('./.github/actions/stage/index.js').then(m => m.extractTree(process.argv[1]))" $archive.FullName
'''


def stage_job(index, mode, extra_steps_first='', extra_steps_last=''):
    prev = f'stage-{index - 1}'
    lines = [f'  stage-{index}:']
    if index > 1:
        lines.append(f'    needs: {prev}')
    lines += ['    runs-on: windows-2022', '    timeout-minutes: 360', '    steps:',
              '      - uses: actions/checkout@v7', '        with:', '          submodules: recursive']
    finished = 'false' if index == 1 else f'${{{{ needs.{prev}.outputs.finished }}}}'
    if index > 1:
        # Nothing to do once an earlier stage finished: skip the slow setup.
        lines += ['      - uses: ./.github/actions/prepare',
                  f"        if: needs.{prev}.outputs.finished != 'true'"]
    else:
        lines += ['      - uses: ./.github/actions/prepare']
    body = '\n'.join(lines) + '\n'
    if index == 1:
        body += extra_steps_first
    skip = f"        if: needs.{prev}.outputs.finished != 'true'\n" if index > 1 else ''
    resumable = index == 1 and mode == 'release'
    if index > 1:
        from_artifact = 'true'
    elif resumable:
        from_artifact = "${{ inputs.resume_run != '' }}"
    else:
        from_artifact = 'false'
    body += f'''      - id: stage
        uses: ./.github/actions/stage
{skip}        with:
          finished: {finished}
          from_artifact: {from_artifact}
          mode: {mode}
          jobs: '4'
'''
    if resumable:
        # Continue another run's saved build state (new patches are resynced).
        body += ('          resume_run: ${{ inputs.resume_run }}\n'
                 '        env:\n'
                 '          GITHUB_TOKEN: ${{ github.token }}\n')
    if mode == 'dev':
        body += "          publish_tree: ${{ github.ref == 'refs/heads/main' }}\n"
    body += extra_steps_last
    # A skipped stage passes the earlier result through.
    passthrough = f' || needs.{prev}.outputs.finished' if index > 1 else ''
    body += f'    outputs:\n      finished: ${{{{ steps.stage.outputs.finished{passthrough} }}}}\n'
    return body


def complete_job(last):
    return f'''  complete:
    needs: stage-{last}
    runs-on: ubuntu-latest
    steps:
      - name: Ensure the build finished
        run: |
          if [ "${{{{ needs.stage-{last}.outputs.finished }}}}" != "true" ]; then
            echo "Build did not finish within {last} stages."
            exit 1
          fi
'''


def unpack_portable(download_with):
    return f'''      - uses: actions/checkout@v7
      - uses: actions/setup-python@v7
        with:
          python-version: '3.12'
      - uses: actions/download-artifact@v8
        with:
          name: nadhr-windows-x64
          path: dist
{download_with}      - name: Unpack portable build
        shell: pwsh
        run: |
          $zip = Get-ChildItem dist -Filter 'nadhr_*_portable.zip' | Select-Object -First 1
          if (-not $zip) {{ throw 'Portable zip not found in build artifact' }}
          Expand-Archive $zip.FullName -DestinationPath portable
          $exe = Get-ChildItem portable -Recurse -Filter chrome.exe | Select-Object -First 1
          if (-not $exe) {{ throw 'chrome.exe not found in portable zip' }}
          "NADHR_EXE=$($exe.FullName)" >> $env:GITHUB_ENV
'''


RELEASE_SMOKE_JOB = ('''  smoke-test:
    needs: complete
    runs-on: windows-2022
    steps:
''' + unpack_portable('') + smoke_steps('$env:NADHR_EXE'))


def smoke_workflow():
    return '''# GENERATED by devutils/generate_workflows.py - edit that file, not this one.
# Re-runs the launch smoke test against the packaged browser of an earlier
# build-windows run, using the smoke test from the branch this is run on.
# Takes minutes, so test changes do not need a new build.
name: smoke
on:
  workflow_dispatch:
    inputs:
      run_id:
        description: build-windows run whose nadhr-windows-x64 artifact to test
        required: true

permissions:
  contents: read
  actions: read

jobs:
  smoke-test:
    runs-on: windows-2022
    steps:
''' + unpack_portable('''          run-id: ${{ inputs.run_id }}
          github-token: ${{ github.token }}
''') + smoke_steps('$env:NADHR_EXE')


def release_workflow(stages=16):
    head = '''# GENERATED by devutils/generate_workflows.py - edit that file, not this one.
# Release build of Nadhr for Windows x64: official build with PGO and ThinLTO,
# packaged and smoke-tested. A full Chromium build needs far longer than one
# job's 6 h limit, so it runs as chained stages; each resumes the previous one.
name: build-windows
on:
  workflow_dispatch:
    inputs:
      resume_run:
        description: >-
          Optional: id of an earlier build-windows run (within 2 days) whose
          saved build state to continue from; patch changes are resynced and
          only affected files recompile.
        required: false
        default: ''
  push:
    tags: ['v*']

permissions:
  contents: read
  actions: read

concurrency:
  group: build-windows-${{ github.ref }}
  cancel-in-progress: false

jobs:
'''
    jobs = ''.join(stage_job(i, 'release') for i in range(1, stages + 1))
    return head + jobs + complete_job(stages) + RELEASE_SMOKE_JOB


def dev_workflow(stages=8):
    head = '''# GENERATED by devutils/generate_workflows.py - edit that file, not this one.
# Development build of Nadhr for Windows x64 (non-official, no PGO/LTO, no symbols).
# Normally incremental: it restores the latest dev tree built on main,
# re-patches only the files whose patches changed (utils/tree_state.py), and
# recompiles only what depends on them. seed=true builds a dev tree from
# scratch (needed once, and after upstream or download changes).
# Never use these binaries for distribution.
name: build-dev
on:
  workflow_dispatch:
    inputs:
      seed:
        description: Build the dev tree from scratch instead of restoring it
        type: boolean
        default: false

permissions:
  contents: read
  actions: read

concurrency:
  group: build-dev-${{ github.ref }}
  cancel-in-progress: false

jobs:
'''
    jobs = ''.join(stage_job(i, 'dev',
                             extra_steps_first=RESTORE_DEV_TREE if i == 1 else '',
                             extra_steps_last=SMOKE)
                   for i in range(1, stages + 1))
    return head + jobs + complete_job(stages)


LINUX_FREE_DISK = '''      - name: Free disk space (the build tree needs most of it)
        run: |
          sudo rm -rf /usr/local/lib/android /usr/local/.ghcup /usr/lib/jvm \\
            /usr/lib/google-cloud-sdk /usr/share/dotnet /usr/share/swift /opt/ghc
          df -h /
'''

LINUX_LOAD = '''      - uses: actions/download-artifact@v8
        with:
          name: linux-image
          path: /tmp/image
      - name: Load build image
        run: docker load -i /tmp/image/nadhr-linux-builder.tar
      - uses: actions/download-artifact@v8
        with:
          name: linux-tree
          path: /tmp/tree
      - name: Restore build tree
        run: |
          zstd -d -c /tmp/tree/linux-tree.tar.zst | tar -xf -
          rm -rf /tmp/tree
'''

LINUX_SAVE = '''      - name: Archive build tree for the next stage
        if: steps.compile.outputs.status == 'running'
        run: |
          mkdir -p /tmp/tree
          tar -cf - --exclude=build/download_cache --exclude=build/dist build | zstd -T0 -3 -o /tmp/tree/linux-tree.tar.zst
      - uses: actions/upload-artifact@v7
        if: steps.compile.outputs.status == 'running'
        with:
          name: linux-tree
          path: /tmp/tree/linux-tree.tar.zst
          retention-days: 2
          compression-level: 0
          overwrite: true
'''


def linux_stage(index):
    prev = f'stage-{index - 1}' if index > 1 else 'prepare'
    cond = (f"needs.{prev}.outputs.status == 'running'" if index > 1 else 'true')
    return f'''  stage-{index}:
    needs: {prev}
    if: {cond}
    runs-on: ubuntu-24.04
    timeout-minutes: 360
    outputs:
      status: ${{{{ steps.compile.outputs.status }}}}
    steps:
      - uses: actions/checkout@v7
        with:
          submodules: recursive
''' + LINUX_FREE_DISK + LINUX_LOAD + f'''      - name: Compile (time-limited)
        id: compile
        run: |
          rm -f build/.status
          bash platforms/linux/container.sh compile
          echo "status=$(cat build/.status 2>/dev/null || echo failed)" >> "$GITHUB_OUTPUT"
      - name: Package
        if: steps.compile.outputs.status == 'completed'
        run: bash platforms/linux/container.sh package
      - uses: actions/upload-artifact@v7
        if: steps.compile.outputs.status == 'completed'
        with:
          name: nadhr-linux-x64
          path: build/dist/*.tar.xz
          retention-days: 14
''' + LINUX_SAVE


def linux_workflow(stages=6):
    head = '''# GENERATED by devutils/generate_workflows.py - edit that file, not this one.
# Linux x64 build of Nadhr, in ungoogled-chromium-portablelinux's container
# (platforms/linux). Chained stages like the Windows build; the build tree is
# handed on with tar|zstd. Upstream builds the same release in 2 to 3 stages.
name: build-linux
on:
  workflow_dispatch:
  push:
    tags: ['v*']

permissions:
  contents: read

concurrency:
  group: build-linux-${{ github.ref }}
  cancel-in-progress: false

defaults:
  run:
    shell: bash

jobs:
  prepare:
    runs-on: ubuntu-24.04
    timeout-minutes: 360
    outputs:
      status: running
    steps:
      - uses: actions/checkout@v7
        with:
          submodules: recursive
''' + LINUX_FREE_DISK + '''      - name: Build image (upstream base + Nadhr layer)
        run: |
          bash platforms/linux/container.sh image
          mkdir -p /tmp/image
          docker save nadhr-linux-builder -o /tmp/image/nadhr-linux-builder.tar
      - uses: actions/upload-artifact@v7
        with:
          name: linux-image
          path: /tmp/image/nadhr-linux-builder.tar
          retention-days: 2
      - name: Fetch, patch and configure
        run: bash platforms/linux/container.sh prepare
      - name: Archive build tree
        run: |
          mkdir -p /tmp/tree
          tar -cf - --exclude=build/download_cache build | zstd -T0 -3 -o /tmp/tree/linux-tree.tar.zst
      - uses: actions/upload-artifact@v7
        with:
          name: linux-tree
          path: /tmp/tree/linux-tree.tar.zst
          retention-days: 2
          compression-level: 0
'''
    jobs = ''.join(linux_stage(i) for i in range(1, stages + 1))
    smoke = f'''  smoke-test:
    needs: [{', '.join(f'stage-{i}' for i in range(1, stages + 1))}]
    if: always() && contains(needs.*.outputs.status, 'completed')
    runs-on: ubuntu-24.04
    steps:
      - uses: actions/checkout@v7
      - uses: actions/download-artifact@v8
        with:
          name: nadhr-linux-x64
          path: dist
      - name: Unpack
        run: |
          mkdir portable && tar -xJf dist/*.tar.xz -C portable
          echo "NADHR_EXE=$(find portable -maxdepth 2 -name chrome -type f | head -1)" >> "$GITHUB_ENV"
      - name: Launch smoke test
        run: |
          sudo apt-get -y install xvfb > /dev/null
          xvfb-run -a python3 devutils/smoke_test.py "$NADHR_EXE" --expect-content-blocking \\
            --check-default-profile --check-ublock-policies | tee smoke-test.txt
          exit ${{PIPESTATUS[0]}}
      - name: Nadhr feature tests
        run: |
          python3 devutils/browser_tests.py "$NADHR_EXE" | tee browser-tests.txt
          exit ${{PIPESTATUS[0]}}
      - uses: actions/upload-artifact@v7
        if: always()
        with:
          name: smoke-test-evidence-linux
          path: |
            smoke-test.txt
            browser-tests.txt
            layout-screenshots
'''
    return head + jobs + smoke


def main():
    (WORKFLOWS / 'build-windows.yml').write_text(release_workflow(), encoding='utf-8',
                                                 newline='\n')
    (WORKFLOWS / 'build-dev.yml').write_text(dev_workflow(), encoding='utf-8', newline='\n')
    (WORKFLOWS / 'smoke.yml').write_text(smoke_workflow(), encoding='utf-8', newline='\n')
    (WORKFLOWS / 'build-linux.yml').write_text(linux_workflow(), encoding='utf-8',
                                               newline='\n')
    print('wrote build-windows.yml, build-dev.yml, smoke.yml and build-linux.yml')


if __name__ == '__main__':
    main()
