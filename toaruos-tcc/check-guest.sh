#!/usr/bin/env bash
# check-guest.sh — headless smoke tests for the complete TinyCC ramdisk.
set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
BUILD="$REPO_ROOT/_build"
export WORK=${WORK:-$BUILD/toaruos-tcc-demo-vm}
export KERNEL=${KERNEL:-$BUILD/toaru-kernel-tcc/kernel.mb}
export INITRD=${INITRD:-$BUILD/toaru-userland-tcc/ramdisk.igz}
export VISIBLE=0 HEADLESS=1
VM="$REPO_ROOT/scripts/toaru-vm.sh"
PAYLOAD_TEST=${PAYLOAD_TEST:-0}

started=0
cleanup() {
    if (( started )); then "$VM" stop >/dev/null 2>&1 || true; fi
}
trap cleanup EXIT

wait_for() { # wait_for <marker> [seconds]
    local marker=$1 seconds=${2:-40} i
    for i in $(seq 1 "$seconds"); do
        "$VM" log 4000 2>/dev/null | grep -qF "$marker" && return 0
        sleep 1
    done
    return 1
}

send_raw() { printf '%s' "$1" > "$WORK/in"; }

echo "== checking the complete TinyCC system and /extras in a headless VM ..."
"$VM" stop >/dev/null 2>&1 || true
"$VM" start || exit 1
started=1
answered=0
for _ in $(seq 1 60); do
    "$VM" log 10 2>/dev/null | grep -q 'root@livecd' && break
    if (( ! answered )) && grep -Fq "$(printf '\033')[6n" "$WORK/out.log" 2>/dev/null; then
        "$VM" send "$(printf '\033[24;80R')" >/dev/null 2>&1 || true
        answered=1
    fi
    sleep 1
done
"$VM" log 10 2>/dev/null | grep -q 'root@livecd' || {
    echo "error: guest did not reach root@livecd" >&2
    exit 1
}

"$VM" send 'echo TOARU_TCC_"OK"; uname -a; ps; hello; esh -v; echo TOARU_TCC_"DONE"'
wait_for 'TOARU_TCC_DONE' 20 || { echo "error: basic guest smoke test timed out" >&2; exit 1; }
for expected in 'Misaka ' 'PID CMD' 'Hello, world.' 'esh 1.'; do
    grep -Fq "$expected" "$WORK/out.log" || { echo "error: missing guest output: $expected" >&2; exit 1; }
done

"$VM" send '/extras/tcc_test; echo PAYLOAD_T1_"DONE"'
wait_for 'PAYLOAD_T1_DONE' 30 || { echo "error: /extras/tcc_test timed out" >&2; exit 1; }
"$VM" send 'tcc -o /tmp/tcc_hello /extras/examples/tcc_hello.c ; /tmp/tcc_hello; echo PAYLOAD_T2_"DONE"'
wait_for 'PAYLOAD_T2_DONE' 40 || { echo "error: guest tcc could not compile tcc_hello" >&2; exit 1; }
"$VM" send '/extras/compile_examples.sh; echo PAYLOAD_T3_"DONE"'
wait_for 'PAYLOAD_T3_DONE' 120 || { echo "error: compile_examples.sh timed out" >&2; exit 1; }

text=$("$VM" log 100000 2>/dev/null || true)
for expected in 'ctor=1' 'TinyCC inside ToaruOS' '1+2+...+10 = 55'; do
    grep -Fq "$expected" <<< "$text" || { echo "error: missing payload output: $expected" >&2; exit 1; }
done
if grep -Fq 'tcc failed on' <<< "$text"; then
    echo "error: an example failed to compile" >&2
    exit 1
fi

# The interactive UI checks are opt-in: they are slower and terminal timing is
# inherently sensitive. PAYLOAD_TEST=1 runs the same MC/Tiny IDE checks as
# run-toaru.sh; the default still verifies every compiler example above.
if (( ! PAYLOAD_TEST )); then
    if grep -Eq 'Segmentation fault|Panic!|unsupported relocation|TRACE ' "$WORK/out.log"; then
        echo "error: guest reported a crash or unsupported relocation" >&2
        exit 1
    fi
    echo "== guest checks passed: core userland, guest tcc and all examples"
    echo "== optional UI checks: PAYLOAD_TEST=1 $0"
    exit 0
fi

# mini-commander: run a command on its command line, return with F9, quit F10.
"$VM" send '/bin/mc /extras/examples'
mc_ready=0
for _ in $(seq 1 20); do
    "$VM" log 4000 2>/dev/null | grep -aq 'Quit' && { mc_ready=1; break; }
    sleep 1
done
(( mc_ready )) || { echo "error: mini-commander did not draw its panels" >&2; exit 1; }
sleep 1
send_raw 'echo __MC_ENTER__'
sleep 2
send_raw "$(printf '\r')"
wait_for '\[F9\] return to mini-commander' 20 || {
    echo "error: mini-commander did not display the F9 return hint" >&2
    exit 1
}
grep -aqF $'\033[0;97;44m [F9] return to mini-commander' "$WORK/out.log" || {
    echo "error: mini-commander F9 hint has incorrect styling" >&2
    exit 1
}
send_raw "$(printf '\033[20~')"
sleep 1
send_raw "$(printf '\033[21~')"
sleep 2
"$VM" send 'echo __MC_QUIT__'
wait_for '__MC_QUIT__' 20 || { echo "error: mini-commander did not exit on F10" >&2; exit 1; }

# Tiny IDE: open the example, build/run with F5 and quit with F10.
"$VM" send 'tiny-ide /extras/examples/tcc_hello.c'
ready=0
for _ in $(seq 1 20); do
    "$VM" log 4000 2>/dev/null | grep -aq 'EXPLORER' && { ready=1; break; }
    sleep 1
done
(( ready )) || { echo "error: Tiny IDE did not draw its UI" >&2; exit 1; }
send_raw "$(printf '\033[15~')"
built=0
for _ in $(seq 1 90); do
    "$VM" log 60 2>/dev/null | grep -aqE '1\+2\+\.\.\.\+10 ?= ?55' && { built=1; break; }
    sleep 1
done
(( built )) || { echo "error: Tiny IDE F5 did not build and run the example" >&2; exit 1; }
send_raw "$(printf '\033[21~')"
sleep 1
"$VM" send 'echo __TI_QUIT__'
wait_for '__TI_QUIT__' 20 || { echo "error: Tiny IDE did not return to the shell" >&2; exit 1; }

if grep -Eq 'Segmentation fault|Panic!|unsupported relocation|TRACE ' "$WORK/out.log"; then
    echo "error: guest reported a crash or unsupported relocation" >&2
    exit 1
fi
echo "== guest checks passed: core userland, tcc, all examples, mini-commander and Tiny IDE"
