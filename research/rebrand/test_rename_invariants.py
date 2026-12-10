#!/usr/bin/env python3
"""Invariants of the OVITO->Kink rename. Run from the repo root: python3 research/rebrand/test_rename_invariants.py [build_dir]"""
import re, subprocess, sys, pathlib

def grep(pat, *paths):
    r = subprocess.run(['git', 'grep', '-nIE', pat, '--', *paths], capture_output=True, text=True)
    return [l for l in r.stdout.splitlines() if l]

SCOPE = ['CMakeLists.txt', 'cmake', 'src', 'doc', '.github', ':!src/3rdparty', ':!LICENSE*']
fails = []
def check(name, hits):
    print(('FAIL ' if hits else 'ok   ') + name)
    if hits: fails.append(name); [print('   ', h[:200]) for h in hits[:8]]

check('no dangling ${OVITO_*} CMake variables', grep(r'\$\{OVITO_[A-Z_]+\}', *SCOPE))
check('no OVITO_ identifiers outside copyright lines', [h for h in grep(r'\bOVITO_[A-Z_]+', *SCOPE) if 'Copyright' not in h])
check('no invented upstream URLs', grep(r'(https?://|www\.)[^ "<>)]*(kink-pro|\?kink=|pypi\.org/project/kink|anaconda\.org/conda-forge/kink|matsci\.org/[^ ]*kink|docs\.ovito\.org/[^ ]*kink|kink-org)', *SCOPE))
check('legal header kept', [h for h in grep(r'This file is part of Kink \(Open|Kink is free software|Kink is distributed in the hope|Kink GmbH', *SCOPE)])
check('no src/ovito dir left', [str(p) for p in pathlib.Path('src/ovito').glob('**/*')] if pathlib.Path('src/ovito').exists() else [])
if len(sys.argv) > 1:
    ninja = pathlib.Path(sys.argv[1]) / 'build.ninja'
    m = re.search(r'KINK_COPYRIGHT_NOTICE=(\S+)', ninja.read_text()) if ninja.exists() else None
    check('copyright notice compiled in is not empty', [] if m and m.group(1) not in ('\\"\\"', '""') else ['KINK_COPYRIGHT_NOTICE empty'])
sys.exit(1 if fails else 0)
