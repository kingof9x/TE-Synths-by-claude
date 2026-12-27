#!/usr/bin/env python3
"""Fetch the op1r plugin SDK, test the plugins on a PC and build the plugin files for the OP-1.

    python3 build.py fetch            op1r-src at the commit pinned in op1r.json -> .op1r/
    python3 build.py check [name...]  host tests (sanitizers), a WAV and a screen PNG per plugin -> out/check/<name>/
    python3 build.py build [name...]  plugin files -> out/plugins/<name>.op1p (needs the Blackfin compiler:
                                      tools/build-toolchain.sh, found on PATH or in ~/bfin/bin)

check needs a C compiler and Python 3 with pycairo; build also needs pyelftools.
"""
import json, os, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
PIN = json.load(open(os.path.join(HERE, 'op1r.json')))
SRC = os.path.join(HERE, '.op1r')
SDK = os.path.join(SRC, 'synth_sdk')
PLUGINS = os.path.join(HERE, 'plugins')
OUT = os.path.join(HERE, 'out')


def run(*cmd, **kw):
    return subprocess.run(cmd, check=True, **kw)


def fetch():
    if not os.path.isdir(os.path.join(SRC, '.git')):
        os.makedirs(SRC, exist_ok=True)
        run('git', 'init', '-q', SRC)
        run('git', '-C', SRC, 'remote', 'add', 'origin', PIN['repo'])
    head = subprocess.run(['git', '-C', SRC, 'rev-parse', 'HEAD'], capture_output=True, text=True).stdout.strip()
    if head != PIN['commit']:
        run('git', '-C', SRC, 'fetch', '-q', '--depth', '1', 'origin', PIN['commit'])
        run('git', '-C', SRC, 'checkout', '-q', 'FETCH_HEAD')
    print(f'op1r-src {PIN["commit"][:10]} (op1r {PIN["version"]}) in {SRC}')


def names(args):
    all_ = sorted(d for d in os.listdir(PLUGINS) if os.path.isfile(os.path.join(PLUGINS, d, 'plugin.json')))
    bad = [a for a in args if a not in all_]
    if bad:
        sys.exit(f'no plugin {bad} (have: {all_})')
    return args or all_


def check(args):
    failed = []
    for n in names(args):
        out = os.path.join(OUT, 'check', n)
        os.makedirs(out, exist_ok=True)
        r = subprocess.run([sys.executable, os.path.join(SDK, 'pluginkit.py'), 'check', os.path.join(PLUGINS, n), '-o', out])
        if r.returncode:
            failed.append(n)
    if failed:
        sys.exit(f'check failed: {failed}')
    print('all checks passed')


def build(args):
    home_bin = os.path.expanduser('~/bfin/bin')
    if os.path.isdir(home_bin):
        os.environ['PATH'] = home_bin + os.pathsep + os.environ['PATH']
    sys.path.insert(0, SDK)
    import make_plugin                      # op1r's builder; it runs the compiler in Docker, here it runs it directly

    def native(script):
        run('sh', '-ec', script, cwd=SDK)
    make_plugin.docker = native
    out = os.path.join(OUT, 'plugins')
    for n in names(args):
        make_plugin.build(os.path.join(PLUGINS, n), out)


if __name__ == '__main__':
    cmd, rest = (sys.argv[1], sys.argv[2:]) if len(sys.argv) > 1 else ('', [])
    if cmd == 'fetch':
        fetch()
    elif cmd == 'check':
        check(rest)
    elif cmd == 'build':
        build(rest)
    else:
        sys.exit(__doc__)
