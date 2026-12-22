#!/usr/bin/env python3
"""uncovered.py - instructions of the assembled listing in [FROM, TO) that a coverage file
(nmd-oracle --coverage) never executed.

Usage: uncovered.py LISTING COVERAGE FROM TO   (addresses in hex)
"""
import re, sys
lst, covf, lo, hi = sys.argv[1], sys.argv[2], int(sys.argv[3], 16), int(sys.argv[4], 16)
cov = set()
for line in open(covf):
    f = line.split()
    if f:
        try: cov.add(int(f[0], 16))
        except ValueError: pass
pat = re.compile(r'\(\d+\)\s+\d+/\s+([0-9A-F]+) : [0-9A-F]{4}[0-9A-F ]*?\s{2,}\t*!?([a-z_].*)')
for line in open(lst, encoding='latin1'):
    m = pat.match(line)
    if m and lo <= int(m.group(1), 16) < hi and not m.group(2).startswith('dc.'):
        if int(m.group(1), 16) not in cov:
            print('%06X  %s' % (int(m.group(1), 16), m.group(2).split(';')[0].strip()))
