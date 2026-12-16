#!/usr/bin/env bash
set -euo pipefail

if [[ "$(uname -m)" != "x86_64" ]]; then
  echo "build-x86.sh must run on an x86_64 host; use build-native.sh on the device." >&2
  exit 1
fi

exec "$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)/build-native.sh" "$@"
