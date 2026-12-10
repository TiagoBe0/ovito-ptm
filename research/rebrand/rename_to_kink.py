#!/usr/bin/env python3
"""Rename OVITO -> Kink across the build/source tree (content + paths). Idempotent.

usage: rename_to_kink.py ROOT [--apply]
Keeps legal notices (Copyright lines, 'OVITO GmbH', upstream URLs, attribution) untouched,
and never touches LICENSE*, src/3rdparty, odd/, memory/board files or research analysis scripts.
"""
import os, re, subprocess, sys

root = os.path.abspath(sys.argv[1]); apply_ = '--apply' in sys.argv
INCLUDE = ['src', 'cmake', 'doc', '.github', 'CMakeLists.txt', 'cmake-variants.json', '.gitlab-ci.yml',
           'README.md', 'README.txt', 'CONTRIBUTING.md', 'compile_guide.md', 'research/linux_build']
SKIP_PREFIX = ('src/3rdparty/',)
# Only OVITO-authored glue inside 3rdparty is rewritten; vendored library sources stay untouched.
THIRD_OK = re.compile(r'^src/3rdparty/([^/]+/CMakeLists\.txt|CMakeLists\.txt|netcdf_integration/[^/]+|ptm/(README\.md|ptm_index\.cpp))$')
SKIP_NAME = re.compile(r'(^|/)LICENSE[^/]*$')
PROTECT = re.compile(r'(?:https?://|www\.)[^\s"\'<>)\]`\\]*|(?i:copyright[^\n$]*)|OVITO GmbH|(?i:ovito\.org)|github\.com/ovito\S*|gitlab\.com/stuko\S*|Based on OVITO[^\n]*|Based on Ovito[^\n]*|(?:part of|based on) OVITO \(Open Visualization Tool\)|OVITO is (?:free software|distributed in the hope)|(?:vendor|distributed by|software vendor|proprietary software of|published by the software vendor)[^\n]*')

def sub_text(s):
    held = []
    def hold(m): held.append(m.group(0)); return '\x00%d\x00' % (len(held) - 1)
    s = PROTECT.sub(hold, s)
    s = re.sub(r'\bOVITO\b', 'Kink', s)  # standalone word = brand name, not a macro prefix
    s = s.replace('OVITO', 'KINK').replace('Ovito', 'Kink').replace('ovito', 'kink')
    return re.sub('\x00(\\d+)\x00', lambda m: held[int(m.group(1))], s)

def sub_path(p):  # components only; protected names are LICENSE*
    return '/'.join(c if SKIP_NAME.search(c) else c.replace('OVITO', 'KINK').replace('Ovito', 'Kink').replace('ovito', 'kink')
                    for c in p.split('/'))

files = subprocess.check_output(['git', '-C', root, 'ls-files', '-z']).decode().split('\0')
files = [f for f in files if f and any(f == i or f.startswith(i + '/') for i in INCLUDE)
         and (not f.startswith(SKIP_PREFIX) or THIRD_OK.match(f)) and not SKIP_NAME.search(f) and os.path.isfile(os.path.join(root, f))]
nc = npth = 0; clashes = []
for f in files:
    p = os.path.join(root, f)
    try: txt = open(p, encoding='utf-8', newline='').read()
    except (UnicodeDecodeError, OSError): txt = None
    if txt is not None:
        new = sub_text(txt)
        if new != txt:
            nc += 1
            if apply_: open(p, 'w', encoding='utf-8', newline='').write(new)
    np_ = sub_path(f)
    if np_ != f:
        npth += 1
        if os.path.exists(os.path.join(root, np_)): clashes.append((f, np_))
        elif apply_:
            os.makedirs(os.path.dirname(os.path.join(root, np_)), exist_ok=True)
            os.rename(p, os.path.join(root, np_))
print(f'files in scope {len(files)}, content changed {nc}, paths renamed {npth}, clashes {len(clashes)}')
for c in clashes[:20]: print('CLASH', c)
