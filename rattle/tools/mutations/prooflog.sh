#!/bin/bash
# usage: prooflog.sh "<crate:target>" "<change>" bazel-args...   (run from the rattle module dir)
# Runs one Bazel proof build in its own systemd scope, logs its output to a temp file (whose path it
# prints first), and appends a row with wall time, CPU time and peak memory to PROOF_TIMES.md.
# BAZEL overrides the bazel command (e.g. a sandboxed wrapper); taskset keeps it off the timing cores.
set -u
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../.." && pwd)
BAZEL=${BAZEL:-bazel}; CPUS=${PROOF_CPUS:-4-11,16-23}
tgt="$1"; chg="$2"; shift 2
out=$(mktemp "${TMPDIR:-/tmp}/prooflog.XXXXXX")
T0=$(date +%s.%N)
systemd-run --user --scope --quiet --unit=proof-$$ bash -c '
cg=/sys/fs/cgroup$(cut -d: -f3 /proc/self/cgroup)
taskset -c '"$CPUS"' '"$BAZEL"' --batch "$@" --profile='"$out"'.prof > '"$out"' 2>&1
echo "cpu_usec $(grep usage_usec $cg/cpu.stat | cut -d" " -f2) peak $(cat $cg/memory.peak)" > '"$out"'.cg' _ "$@"
T1=$(date +%s.%N)
wall=$(python3 -c "t=$T1-$T0; print(f'{int(t//60)}:{t%60:05.2f}')")
read _ cpu _ peak < $out.cg
cpu=$(python3 -c "print(round($cpu/1e6,1))"); rss=$(python3 -c "print(round($peak/1048576))")
if grep -q "Build completed successfully" $out; then res="OK, 0 errors"; else res="$(grep -c '^error' $out) error(s): $(grep '^error' $out | head -3 | cut -c1-90 | tr '\n' ';' | tr '|' '/')"; fi
bz=$(grep "Elapsed time" $out | sed 's/.*Elapsed time: //;s/,.*//')
echo "| $(date '+%F %H:%M') | $tgt | $chg | warm (std from action cache) | $wall (bazel $bz) | $cpu s | $rss MB (cgroup peak) | $res [cgroup scope] |" >> "$ROOT/PROOF_TIMES.md"
echo $out; grep "^error" $out | head -30; tail -3 $out
