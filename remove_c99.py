#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
Remove every `--c99` from a Keil project file.

Fixes:  armclang: error: unknown argument: '--c99'

Usage (close Keil first, otherwise it will overwrite the file on exit):
    python remove_c99.py                 # defaults to project.uvprojx
    python remove_c99.py other.uvprojx
"""
import shutil
import sys

path = sys.argv[1] if len(sys.argv) > 1 else 'project.uvprojx'

with open(path, 'r', encoding='utf-8', newline='') as f:
    text = f.read()

count = text.count('--c99')
if count == 0:
    print('%s: no --c99 found, nothing to do' % path)
    sys.exit(0)

shutil.copyfile(path, path + '.bak')
with open(path, 'w', encoding='utf-8', newline='') as f:
    f.write(text.replace('--c99', ''))

print('%s: removed %d --c99 (backup: %s.bak)' % (path, count, path))
