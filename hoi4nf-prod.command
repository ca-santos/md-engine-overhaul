#!/bin/bash
set -uo pipefail
DIR="$(cd "$(dirname "$0")" && pwd)"
cd "$DIR" || exit 1
"$DIR/hoi4nf" run-prod --yes "$@"
rc=$?
if [ $rc -ne 0 ]; then
  echo ""
  read -rp "Failed to start (exit code $rc). Press Enter to close..." _
fi
exit $rc
