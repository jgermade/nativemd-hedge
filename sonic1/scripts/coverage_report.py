#!/usr/bin/env python3
"""coverage_report.py - which instructions of each routine with C no suite state reaches.

For every routine, the instructions statically reachable from its entry in the assembled
listing are compared with the coverage the suite's oracle runs recorded (s1-suite
--coverage). Reachable means: fall-through, branches (Bcc, BRA, DBcc), jump tables
(`jmp/jsr Label(pc,dN)` and their `dc.w X-Label` entries, offsetTable / zoneOffsetTable
macros included), and calls (BSR / JSR / JMP to
a label) into code of the same source file that has no C entry of its own. Calls into
other files or into routines with their own C entry are not followed: those have their
own suites, or run as original code.

Usage: coverage_report.py LISTING SYMFILE ROUTINES COVDIR [--unreachable FILE] [--detail N]
  ROUTINES  file with one routine name per line (the routine table)
  COVDIR    holds NAME.cov for each routine (missing file: no report for it)
  FILE      known unreachable instructions: "ADDR reason" per line; listed apart
  --no-c RUN  instead: the instructions a run executed (RUN: nmd-oracle --coverage file)
            that no routine with C reaches, grouped by enclosing global label, most first
            (what to give C next; COVDIR is then unused)
Prints one line per routine (reachable, covered, uncovered) and the uncovered
instructions of the routines that have any (at most N lines each).
"""
import os, re, sys

LINE = re.compile(r'^(?:\((\d+)\))?\s*(\d+)/\s*([0-9A-F]+) : (.*)$')
CODE = re.compile(r'^([0-9A-F]{4}(?: [0-9A-F]{4})*)\s+(.*)$')
BRANCH = re.compile(r'^(b(?:ra|hi|ls|cc|cs|hs|lo|ne|eq|vc|vs|pl|mi|ge|lt|gt|le)|db\w+)(?:\.[sw])?$')

def load_syms(path):
    syms = {}
    for line in open(path):
        f = line.split()
        if len(f) == 2:
            syms[f[1]] = int(f[0], 16)
    return syms

def parse_listing(path):
    """Instructions and labels in listing order, with the source segment of each line."""
    insns = []          # (addr, mnemonic, operands, segment, text)
    words = {}          # addr -> the instruction's code words (branch displacements)
    labels = []         # (addr, name, segment)
    seg, new_seg, last_depth, last_no = 0, 0, None, -1
    open_seg = {}       # depth -> segment of the file open at that depth (resumed after includes)
    for raw in open(path, encoding='latin1'):
        m = LINE.match(raw.rstrip('\n'))
        if not m:
            continue
        depth = int(m.group(1) or 0)
        no = int(m.group(2))
        if last_depth is not None and depth < last_depth and depth in open_seg:
            seg = open_seg[depth]            # back in the including file after an include
        elif depth != last_depth or (no < last_no and no <= 2):
            # an included file, or the next file at this depth (it starts at line 1; a rept
            # block lists its expansion again with the block's own, lower line numbers)
            new_seg += 1
            seg = new_seg
        open_seg[depth] = seg
        for d in [d for d in open_seg if d > depth]:
            del open_seg[d]
        last_depth, last_no = depth, no
        addr = int(m.group(3), 16)
        rest = m.group(4)
        c = CODE.match(rest)
        src = rest if not c else c.group(2)
        src = src.split(';')[0].strip()
        lab = re.match(r'^([A-Za-z_.][A-Za-z0-9_.]*):', src)
        if lab:
            labels.append((addr, lab.group(1), seg))
            src = src[lab.end():].strip()
        if not c or not src:
            continue
        parts = src.lstrip('!').split(None, 1)
        mn = parts[0].lower()
        ops = parts[1].strip() if len(parts) > 1 else ''
        insns.append((addr, mn, ops, seg, src))
        words.setdefault(addr, [int(w, 16) for w in c.group(1).split()])
    return insns, labels, words

def branch_target(addr, mn, code):
    """The target encoded in a Bcc / BRA / DBcc: exact, unlike a local label's name (macro
    expansions repeat names such as .loop)."""
    if not code:
        return None
    if mn.startswith('db'):
        disp = code[1] if len(code) > 1 else None
    else:
        disp = code[0] & 0xFF
        if disp == 0:
            disp = code[1] if len(code) > 1 else None
        elif disp & 0x80:
            disp -= 0x100
    if disp is None:
        return None
    if disp > 0x7FFF:
        disp -= 0x10000
    return addr + 2 + disp

def main():
    lst, symf, routines_f, covdir = sys.argv[1:5]
    detail = int(sys.argv[sys.argv.index('--detail') + 1]) if '--detail' in sys.argv else 12
    syms = load_syms(symf)
    insns, labels, words = parse_listing(lst)
    by_addr = {}
    order = []
    for i, ins in enumerate(insns):
        if ins[0] not in by_addr:
            by_addr[ins[0]] = i
        order.append(ins[0])
    seg_of = {ins[0]: ins[3] for ins in insns}
    # the enclosing global label of each instruction, for local (.label) names
    parent = {}
    labs = sorted((a, n) for a, n, s in labels if not n.startswith('.'))
    li, cur = 0, None
    for ins in insns:
        while li < len(labs) and labs[li][0] <= ins[0]:
            cur = labs[li][1]
            li += 1
        parent[ins[0]] = cur
    names = [l.strip() for l in open(routines_f) if l.strip()]
    known = {}
    if '--unreachable' in sys.argv:
        for l in open(sys.argv[sys.argv.index('--unreachable') + 1]):
            l = l.split('#')[0].strip()
            if l:
                a, _, why = l.partition(' ')
                known[int(a, 16)] = why.strip()
    entries = {syms[n] for n in names if n in syms}

    def resolve(label, at):
        label = label.strip()
        if label.startswith('.'):
            p = parent.get(at)
            for cand in ([p + label] if p else []):
                if cand in syms:
                    return syms[cand]
            # local label of an earlier global (shared tails): search all
            for k, v in syms.items():
                if k.endswith(label) and abs(v - at) < 0x400:
                    return v
            return None
        return syms.get(label)

    raw_tables = {}
    current = None      # the offsetTable macros' table: `current_offset_table := Name`
    for raw in open(lst, encoding='latin1'):
        m = LINE.match(raw.rstrip('\n'))
        if not m:
            continue
        src = m.group(4).split(';')[0]
        c = re.search(r'\.?current_offset_table\s*:=\s*([A-Za-z_][A-Za-z0-9_.]*)', src)
        if c:
            current = c.group(1)
            continue
        t = re.search(r'dc\.w\s+([A-Za-z_][A-Za-z0-9_.]*)\s*-\s*(\.?[A-Za-z_][A-Za-z0-9_.]*)', src)
        if t:
            table = t.group(2)
            if table.lstrip('.') == 'current_offset_table':
                if current is None:
                    continue
                table = current
            raw_tables.setdefault(table, []).append(t.group(1))

    def reachable(entry):
        seen, todo = set(), [entry]
        eseg = seg_of.get(entry)
        while todo:
            a = todo.pop()
            if a in seen or a not in by_addr:
                continue
            seen.add(a)
            i = by_addr[a]
            _, mn, ops, seg, _ = insns[i]
            nxt = insns[i + 1][0] if i + 1 < len(insns) else None
            follow = lambda t: t is not None and t not in entries and seg_of.get(t) == eseg
            m = BRANCH.match(mn)
            if m:
                tgt = branch_target(a, mn, words.get(a))
                if tgt is None:
                    tgt = resolve(ops.split(',')[-1], a)
                if follow(tgt):
                    todo.append(tgt)
                if not mn.startswith('bra') and follow(nxt):
                    todo.append(nxt)
                continue
            if mn in ('rts', 'rte', 'rtr'):
                continue
            if mn in ('jmp', 'jsr', 'bsr', 'bsr.s', 'bsr.w', 'jmp.l', 'jsr.l'):
                tm = re.match(r'^\(?([A-Za-z_.][A-Za-z0-9_.]*)(?:-?\d+)?\(pc,d\d\.w\)', ops)
                if tm:                                    # jump table
                    tl = tm.group(1)
                    for t in raw_tables.get(tl, []):
                        ta = syms.get(t)
                        if ta is not None and ta not in entries:
                            todo.append(ta)
                    # a table of branches (bra.s X; bra.s Y...: EniDec_Index): follow each
                    ti = by_addr.get(syms.get(tl, -1))
                    while ti is not None and ti < len(insns) and insns[ti][1] in ('bra', 'bra.s', 'bra.w'):
                        if insns[ti][0] not in entries:
                            todo.append(insns[ti][0])
                        ti += 1
                else:
                    lm = re.match(r'^\(?([A-Za-z_.][A-Za-z0-9_.]*)\)?(?:\.[lw])?$', ops)
                    tgt = resolve(lm.group(1), a) if lm else None
                    if tgt is not None and tgt not in entries and seg_of.get(tgt) == eseg:
                        todo.append(tgt)
                if mn.startswith('jmp'):
                    continue
                if follow(nxt):
                    todo.append(nxt)
                continue
            if follow(nxt):                       # falling into another entry: a tail call
                todo.append(nxt)
        return seen

    if '--no-c' in sys.argv:
        run = {int(l.split()[0], 16) for l in open(sys.argv[sys.argv.index('--no-c') + 1]) if l.strip()}
        withc = set()
        for n in names:
            if n in syms:
                withc |= reachable(syms[n])
        groups = {}
        for a in run:
            if a in by_addr and a not in withc:
                groups.setdefault(parent.get(a), []).append(a)
        left = sum(len(v) for v in groups.values())
        print('run: %d instructions executed, %d reachable from C, %d not' %
              (len([a for a in run if a in by_addr]), len(run & withc), left))
        for lab, v in sorted(groups.items(), key=lambda kv: -len(kv[1])):
            print('%5d  %06X  %s' % (len(v), min(v), lab))
        return

    total_r = total_u = 0
    reports = []
    for n in names:
        if n not in syms:
            continue
        covf = os.path.join(covdir, n + '.cov')
        if not os.path.exists(covf):
            continue
        cov = {int(l, 16) for l in open(covf) if l.strip()}
        r = reachable(syms[n])
        unc = sorted(a for a in r if a not in cov and a not in known)
        dead = sorted(a for a in r if a not in cov and a in known)
        total_r += len(r)
        total_u += len(unc)
        reports.append((n, len(r), unc, dead))
    for n, nr, unc, dead in reports:
        print('%-34s %5d reachable  %5d covered  %4d known-unreachable  %4d uncovered'
              % (n, nr, nr - len(unc) - len(dead), len(dead), len(unc)))
    print('total: %d reachable instructions, %d uncovered (%.1f%%)'
          % (total_r, total_u, 100.0 * total_u / max(total_r, 1)))
    for n, nr, unc, dead in reports:
        for a in dead:
            print('known unreachable in %s: %06X  %s  -- %s' % (n, a, insns[by_addr[a]][4], known[a]))
    for n, nr, unc, dead in reports:
        if not unc:
            continue
        print('\n%s: %d uncovered' % (n, len(unc)))
        for a in unc[:detail]:
            print('  %06X  %s' % (a, insns[by_addr[a]][4]))
        if len(unc) > detail:
            print('  ... %d more' % (len(unc) - detail))

main()
