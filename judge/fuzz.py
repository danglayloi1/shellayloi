import random
import os, shutil, subprocess
import sys
import re
PREFIX = re.compile(rb'(bash: line \d+: |shellayloi: )')
def norm(b):
    return PREFIX.sub(b'', b)

NAMES = ['echo', 'echo', 'echo', 'true', 'false', 'cat', 'wc -c', 'tr a-z A-Z', "printf '%s-'", 'head -n 1']
ARGS = ['abc', 'x', '"a $X b"', "'$X'", '$X', '${X}', '$?', r'a\ b', '~', '""', '$X$X', 'a$X', '*', 'f*', '"*"', 'f?', '[f]1', r'\*', '$Y', '"$Y"']
REDIRS = ['> f1', '>> f2', '< f1', '2> f3', '2>&1', '&> f4', '>&2']
SPECIAL = ["export X='p  q'", 'unset X', 'cd sub', 'cd ~', 'Y=b', "Y='p  q'", 'Y=$X', 'Y=x echo $Y']

FILES = ['f1', 'f2', 'f3', 'f4']
def gen_command(rng, files_ok=True):
    if rng.random() < 0.15:
        return rng.choice(SPECIAL)

    name = rng.choice(NAMES)
    parts = name.split()
    if name in ('echo', 'true', 'false', "printf '%s-'"):
        parts += [rng.choice(ARGS) for _ in range(rng.randint(0, 3))]
    elif name in ('cat', 'wc -c', 'head -n 1') and files_ok:
        parts += [rng.choice(FILES) for _ in range(rng.randint(0, 2))]

    redirs = REDIRS if files_ok else ['2>&1']
    for _ in range(rng.randint(0, 2)):
        if rng.random() < 0.3:
            parts.append(rng.choice(redirs))
    return ' '.join(parts)

def gen_pipeline(rng):
    n = rng.choice([1, 1, 2, 3])
    parts = [gen_command(rng, files_ok=(n == 1)) for _ in range(n)]
    READERS = ('cat', 'wc', 'tr', 'head')
    first = parts[0]
    if first.split()[0] in READERS and '<' not in first:
        parts[0] = first + ' < /dev/null'
    return ' | '.join(parts)

def gen_and_or(rng):
    cmd = ''
    for i in range(rng.choice([1, 1, 2, 3])):
        if i > 0:
            cmd += rng.choice([' && ', ' || '])
        cmd += gen_pipeline(rng)
    return cmd

def gen_list(rng):
    parts = [gen_and_or(rng) for _ in range(rng.choice([1, 1, 2]))]
    return ' ; '.join(parts)

FINAL = 'cat f1 f2 f3 f4 2>/dev/null; echo $?'
def gen_script(rng):
    lines = [gen_list(rng) for _ in range(rng.randint(1, 3))]
    lines.append(FINAL)
    return '\n'.join(lines) + '\n'

ROOT = '/tmp/shellayloi_fuzz'
WORK = ROOT + '/work'
ENV = {'PATH': os.environ['PATH'], 'HOME': WORK, 'X': 'a  b', 'LC_ALL': 'C'}

def fresh_dir():
    shutil.rmtree(ROOT, ignore_errors=True)
    os.makedirs(WORK + '/sub')

def snapshot():
    files = {}
    for folder, _, names in os.walk(WORK):
        for name in names:
            path = os.path.join(folder, name)
            with open(path, 'rb') as f:
                files[os.path.relpath(path, WORK)] = f.read()
    return files

def run(shell, script):
    fresh_dir()
    try:
        r = subprocess.run([shell], input=script.encode(), cwd=WORK, env=ENV, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=2)
    except subprocess.TimeoutExpired:
        return ('TIMEOUT', None, {}, False)
    asan = b'AddressSanitizer' in r.stderr or b'runtime error' in r.stderr
    files = {name: norm(data) for name, data in snapshot().items()}
    return (norm(r.stdout), r.returncode, files, asan)

def progress(done, total, failed, width=30):
    if not sys.stdout.isatty():
        return
    filled = width * done // total
    bar = '#' * filled + '-' * (width - filled)
    print(f'\r[{bar}] {done}/{total}  mismatches: {failed}', end='', flush=True)

SHELL = os.path.abspath('build/shellayloi')

def main():
    shutil.rmtree('fuzz_failures', ignore_errors=True)
    os.makedirs('fuzz_failures')
    n    = int(sys.argv[1]) if len(sys.argv) > 1 else 200
    seed = int(sys.argv[2]) if len(sys.argv) > 2 else 1
    failed = 0

    for s in range(seed, seed + n):
        script = gen_script(random.Random(s))
        mine = run(SHELL, script)
        ref  = run('bash', script)
        if mine[:3] != ref[:3] or mine[3]:
            failed += 1
            with open(f'fuzz_failures/seed_{s}.txt', 'w') as f:
                f.write(f'--- script ---\n{script}\n')
                f.write(f'--- shellayloi ---\n{mine}\n')
                f.write(f'--- bash ---\n{ref}\n')
            print(f'\rseed {s}: MISMATCH' + (' (sanitizer)' if mine[3] else '') + ' ' * 30)
        progress(s - seed + 1, n, failed)

    print(f'\n{n - failed}/{n} matched')
    sys.exit(failed != 0)

if __name__ == '__main__':
    main()