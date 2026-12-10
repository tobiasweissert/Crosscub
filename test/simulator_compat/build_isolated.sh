#!/bin/sh
# Run from this checkout, not a shared canonical worktree or service manager.
set -eu
cd "$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)"
exec "${PIO:-pio}" run -e sticky-simulator -j1 "$@"
