#!/usr/bin/env bash
set -euo pipefail

branch=$(git rev-parse --abbrev-ref HEAD)
brev=$((10#$(git rev-list --count HEAD)))
day=$((10#$(date +%d) - 1))
hour=$((10#$(date +%H)))
minute=$((10#$(date +%M)))
dirty=$(git status --short --ahead-behind)

min_offset=$(( (day * 24 + hour) * 60 + minute ))
raw_hex=$(od -An -N2 -tx1 /dev/urandom | tr -d ' \n')
rand_hex=$(printf '%03x' $(( 16#$raw_hex & 0xfff )))

if [ "A$dirty" == "A" ]; then
  dirty=""
else
  dirty="-dirty"
fi

printf '%s-b%d-%04x.%s%s\n' "$branch" "$brev" "$min_offset" "$rand_hex" "$dirty"
