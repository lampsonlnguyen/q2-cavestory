#!/usr/bin/env bash
set -euo pipefail
bin="${1:?Usage: check-elf.sh ELF}"
export LC_ALL=C
h=$(readelf -h "$bin")
printf '%s\n' "$h"
grep -q 'Class:.*ELF32' <<< "$h"
grep -q 'Data:.*little endian' <<< "$h"
grep -q 'Machine:.*MIPS' <<< "$h"
grep -q 'Flags:.*nan2008' <<< "$h"
p=$(readelf -lW "$bin")
grep -q 'Requesting program interpreter: /lib/ld-linux-mipsn8.so.1' <<< "$p"
readelf -dW "$bin"
v=$(readelf -VW "$bin")
printf '%s\n' "$v"
if grep -Eq 'GLIBC_2\.(29|[3-9][0-9])([^0-9]|$)' <<< "$v"; then
  echo 'Requires glibc newer than Q2 2.28' >&2
  exit 1
fi
