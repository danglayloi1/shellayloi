import pexpect, time, sys
import os, shutil
import tempfile

PROMPT = r'shellayloi.*\$ '
shells = []

def start():
    sh = pexpect.spawn('./build/shellayloi', encoding='utf-8', timeout=5, env={**os.environ, 'TERM': 'xterm'})
    shells.append(sh)
    sh.expect(PROMPT)
    return sh

def run(sh, cmd):
    sh.sendline(cmd)
    sh.expect(PROMPT)
    return sh.before.splitlines()[1:]

def test_ctrl_c_kills_job():
    sh = start()
    sh.sendline('sleep 100')
    time.sleep(0.3)
    sh.sendcontrol('c')
    sh.expect(PROMPT)
    assert run(sh, 'echo $?') == ['130']
    assert sh.isalive()

def test_ctrl_c_at_prompt():
    sh = start()
    sh.send('abc')
    sh.sendcontrol('c')
    sh.expect(PROMPT)
    assert run(sh, 'echo $?') == ['130']
    assert sh.isalive()

def test_ctrl_z_then_fg():
    sh = start()
    sh.sendline('sleep 100')
    time.sleep(0.3)
    sh.sendcontrol('z')
    sh.expect('Stopped')
    sh.expect(PROMPT)

    out = run(sh, 'jobs')
    assert any('Stopped' in line for line in out)

    sh.sendline('fg')
    time.sleep(0.3)
    sh.sendcontrol('c')
    sh.expect(PROMPT)
    assert run(sh, 'echo $?') == ['130']
    assert sh.isalive()

def test_bg_then_done():
    sh = start()
    sh.sendline('sleep 1')
    time.sleep(0.3)
    sh.sendcontrol('z')
    sh.expect('Stopped')
    sh.expect(PROMPT)

    out = run(sh, 'bg')
    assert any(line.rstrip().endswith('&') for line in out)

    time.sleep(1.5)
    sh.sendline('')
    sh.expect('Done')
    sh.expect(PROMPT)
    assert sh.isalive()

def test_exit_with_stopped():
    sh = start()
    sh.sendline('sleep 100')
    time.sleep(0.3)
    sh.sendcontrol('z')
    sh.expect('Stopped')
    sh.expect(PROMPT)

    sh.sendline('exit')
    sh.expect('stopped jobs')
    sh.expect(PROMPT)
    sh.sendline('exit')
    sh.expect(pexpect.EOF)

def test_vim_suspend():
    if not shutil.which('vim'):
        return
    sh = start()
    sh.sendline('vim')
    sh.expect('~')
    time.sleep(0.5)
    sh.sendcontrol('z')
    sh.expect('Stopped')
    sh.expect(PROMPT)
    assert run(sh, 'echo hi')[-1] == 'hi'

    sh.sendline('fg')
    time.sleep(0.5)
    sh.send(':q!\r')
    sh.expect(PROMPT)

def start(extra_env=None):
    env = {**os.environ, 'TERM': 'xterm', 'HOME': tempfile.mkdtemp(), **(extra_env or {})}
    sh = pexpect.spawn('./build/shellayloi', encoding='utf-8', timeout=5, env=env)
    shells.append(sh)
    sh.expect(PROMPT)
    return sh

def test_rc_file():
    home = tempfile.mkdtemp()
    with open(os.path.join(home, '.shellayloirc'), 'w') as f:
        f.write('# comment\nX=fromrc\n')
    sh = start({'HOME': home})
    assert run(sh, 'echo $X') == ['fromrc']

def test_alias():
    sh = start()
    run(sh, "alias hi='echo hello'")
    assert run(sh, 'hi there') == ['hello there']
    run(sh, "alias ls='ls -d'")
    assert run(sh, 'ls /') == ['/']
    assert run(sh, "'hi'")[-1].endswith('command not found')

def main():
    tests = [(n, f) for n, f in sorted(globals().items()) if n.startswith('test_') and callable(f)]
    failed = 0
    for i, (name, f) in enumerate(tests, 1):
        try:
            f()
            print(f"TEST {i}/{len(tests)} {name}: PASS!")
        except Exception as e:
            failed += 1
            print(f"TEST {i}/{len(tests)} {name}: FAIL! {type(e).__name__}: {e!r}")
            for sh in shells:
                print("--- transcript ---")
                print(sh.before)
        finally:
            for sh in shells:
                sh.close(force=True)  # kill anything left over
            shells.clear()
    print(f"\n{len(tests) - failed}/{len(tests)} passed")
    sys.exit(failed != 0)

if __name__ == '__main__':
    main()