"""A game's Z80 driver in C against the original program interpreted (common/z80bench.c): each
script of runs() with one and the other, the same accesses to the chips at the same cycles and
the same driver RAM as each frame starts. Used by sonic2/scripts/smps.py, sonic1/scripts/dac.py:

  SCRIPT BENCH NMD-TRACEDIFF ROM DIR [--listing FILE.lst] [--jobs N] [--only NAME]

Leaves in DIR the scripts, and coverage.txt: the original's instructions never executed (with
the disassembly's listing; any but the unreachable ones is a failure)."""
import argparse, os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor


def ram_at_frames(trace):
    """The driver RAM's checksum as each frame starts, and whether that is inside an update."""
    out, inside = [], False
    lines = subprocess.run(['grep', '-E', '^# (ram|z80 irq|z80 ret 0038)', trace], capture_output=True, text=True).stdout
    for line in lines.splitlines():
        if line.startswith('# ram'): out.append((line, inside))
        else: inside = line == '# z80 irq'
    return out


def main(runs, start, end, limit, unreachable=()):
    """runs(): (name, frames, PAL, [(frame, Z80 address, value)]). The program's code: the listing's
    lines from one that matches start to one that matches end, below limit."""
    p = argparse.ArgumentParser()
    for a in ('bench', 'tracediff', 'rom', 'dir'): p.add_argument(a)
    p.add_argument('--listing')
    p.add_argument('--jobs', type=int, default=os.cpu_count())
    p.add_argument('--only', default='')
    o = p.parse_args()
    os.makedirs(o.dir, exist_ok=True)
    program = os.path.basename(o.bench)

    def one(run):
        name, frames, pal, script = run
        base = f'{o.dir}/{name}'
        with open(base + '.txt', 'w') as f: f.writelines(f'{fr} {at:04X} {v:02X}\n' for fr, at, v in script)
        for kind, options in (('o', ['--z80-original', '--coverage', base + '.cov']), ('c', [])):
            r = subprocess.run([o.bench, o.rom, '--frames', str(frames), '--script', base + '.txt', '--trace',
                                f'{base}.{kind}.trace', *(['--pal'] if pal else []), *options], capture_output=True, text=True)
            if r.returncode: return name, False, f'{kind}: {r.stderr.strip()[-300:]}', set(), 0
        ram = [ram_at_frames(f'{base}.{k}.trace') for k in 'oc']
        d = subprocess.run([o.tracediff, base + '.o.trace', base + '.c.trace'], capture_output=True, text=True)
        # A frame that starts inside an update (one that takes longer than a frame: a song's
        # unpacking) finds it half way, not at the same instruction in both.
        differ = [n for n, (x, y) in enumerate(zip(ram[0], ram[1])) if x[0] != y[0] and not y[1]]
        same = d.returncode == 0 and not differ and len(ram[0]) == len(ram[1]) == frames
        report = d.stdout.strip().splitlines()
        if d.returncode == 0 and not same:
            report = [f'the driver\'s RAM differs in {len(differ)} frames, from {differ[:1]}']
        covered = {int(x, 16) for x in open(base + '.cov')}
        os.remove(base + '.cov')
        if same:
            for k in 'oc': os.remove(f'{base}.{k}.trace')
        return name, same, '\n'.join(report[-12:]) if not same else report[0], covered, sum(y[1] for y in ram[1])

    todo = [r for r in runs() if o.only in r[0]]
    todo.sort(key=lambda r: -r[1])
    covered, failed, accesses, halves = set(), 0, 0, 0
    with ThreadPoolExecutor(o.jobs) as pool:
        for name, same, report, cov, half in pool.map(one, todo):
            covered |= cov
            halves += half
            if same: accesses += int(re.search(r'(\d+) accesses', report).group(1))
            else:
                failed += 1
                print(f'{name}: FAILED\n{report}')
    frames = sum(r[1] for r in todo)
    print(f'{program}: {len(todo) - failed} / {len(todo)} runs the same, {frames} frames, {accesses} chip accesses, '
          f'the driver\'s RAM at {frames - halves}')
    if o.listing:
        code = {}                                       # address: line
        inside = False
        for line in open(o.listing, errors='replace'):
            m = re.match(r'(?:\(\d+\))?\s*\d+/\s*([0-9A-F]+) :((?: [0-9A-F]{2})+) +\t(.*)', line)
            if re.search(end, line): inside = False
            if re.search(start, line): inside = True
            if m and inside and not re.match(r'(?:\S+\s+)?(?:db|dw|dc|ds|!|bincl|fcb)', m.group(3).strip()):
                code.setdefault(int(m.group(1), 16), m.group(3).split(';')[0].strip().replace('\t', ' '))
        missing = [a for a in sorted(code) if a not in covered and a < limit and a not in unreachable]
        with open(f'{o.dir}/coverage.txt', 'w') as f: f.writelines(f'{a:04X} {code[a]}\n' for a in missing)
        print(f'{program}: {sum(a in covered for a in code)} / {len([a for a in code if a < limit])} instructions of the original executed, '
              f'{sum(a in unreachable for a in code)} unreachable')
        if missing and not o.only: failed += 1
    sys.exit(1 if failed else 0)

