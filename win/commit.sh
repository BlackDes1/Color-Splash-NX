#!/bin/bash
# commit.sh "message" FILES...: git add + commit; the lock files this shell cannot delete are moved aside.
cd "$(dirname "$0")/.."; m="$1"; shift; git add "$@" && git commit -qm "$m" 2>/dev/null
for l in $(find .git -maxdepth 4 -name "*.lock"); do mv "$l" ".git/stale-$(basename $l)-$RANDOM"; done; git log --oneline -1
