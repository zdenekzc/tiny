#!/usr/bin/env bash
# check-arm64-guest.sh — headless QEMU verification for build-arm64-tcc.sh.
set -euo pipefail
REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
export REPO_ROOT
python3 -I - <<'PY'
import os, re, select, subprocess, sys, time
root = os.environ['REPO_ROOT']
work = root + '/_build/toaru-arm64-check-vm'
os.makedirs(work, exist_ok=True)
argv = [
    'qemu-system-aarch64', '-M', 'virt', '-cpu', 'cortex-a72', '-m', '4G', '-smp', '4',
    '-no-reboot', '-display', 'none',
    '-kernel', root + '/_build/toaru-kernel-arm64/bootstub',
    '-append', 'root=/dev/ram0 migrate start=--headless',
    '-fw_cfg', 'name=opt/org.toaruos.initrd,file=' + root + '/_build/toaru-userland-arm64/ramdisk.igz',
    '-fw_cfg', 'name=opt/org.toaruos.kernel,file=' + root + '/_build/toaru-kernel-arm64/misaka-kernel',
    '-fw_cfg', 'name=opt/org.toaruos.gettyargs,string=-a local /dev/ttyS0 115200 xterm',
    '-serial', 'stdio',
]
with open(work + '/serial.log', 'wb') as serial, open(work + '/qemu.log', 'wb') as errors:
    p = subprocess.Popen(argv, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=errors)
    seen = bytearray()
    sent = success = False
    deadline = time.monotonic() + 240
    try:
        while time.monotonic() < deadline:
            ready, _, _ = select.select([p.stdout], [], [], 0.5)
            if not ready:
                if p.poll() is not None:
                    break
                continue
            chunk = os.read(p.stdout.fileno(), 4096)
            if not chunk:
                break
            seen.extend(chunk)
            serial.write(chunk); serial.flush()
            if not sent and b'local@livecd' in seen:
                p.stdin.write(
                    b'echo BASIC_"OK"; uname -a; hello; esh -v; echo BASIC_"DONE"\n'
                    b'/extras/hello; /extras/tcc_test; echo CROSS_"DONE"\n'
                    b'tcc -o /tmp/tcc_hello /extras/examples/tcc_hello.c; /tmp/tcc_hello; echo GUEST_"DONE"\n'
                    b'/extras/compile_examples.sh; echo EXAMPLES_"DONE"\n')
                p.stdin.flush(); sent = True
            if sent and b'EXAMPLES_DONE' in seen:
                success = True
                time.sleep(1)
                break
    finally:
        p.terminate()
        try: p.wait(timeout=3)
        except subprocess.TimeoutExpired: p.kill(); p.wait()

text = re.sub(rb'\x1b\[[0-9;?]*[A-Za-z]', b'', seen).decode('utf-8', 'replace').replace('\r', '\n')
required = ['BASIC_OK', 'BASIC_DONE', 'CROSS_DONE', 'GUEST_DONE', 'EXAMPLES_DONE',
            'Misaka ', 'Hello, world.', 'esh 1.', 'ctor=1', 'TinyCC inside ToaruOS', '1+2+...+10 = 55']
missing = [s for s in required if s not in text]
forbidden = [s for s in ['Segmentation fault', 'Panic!', 'tcc failed on', 'unsupported relocation'] if s in text]
if not sent or missing or forbidden:
    print(text[-12000:])
    print('ARM64 guest check failed: sent=%s missing=%s forbidden=%s' % (sent, missing, forbidden))
    sys.exit(1)
print('ARM64 guest checks passed: core userland, cross/guest tcc and all examples')
PY
