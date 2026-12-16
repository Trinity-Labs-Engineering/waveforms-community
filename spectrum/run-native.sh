#!/usr/bin/env bash
set -euo pipefail

spectrum_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
host_arch="$(uname -m)"
build_dir="${SPECTRUM_BUILD_DIR:-${spectrum_dir}/build-${host_arch}}"
binary="${build_dir}/spectrum_artefacts/${CMAKE_BUILD_TYPE:-Release}/Standalone/Artemis Spectrum"

if [[ ! -x "${binary}" ]]; then
  "${spectrum_dir}/build-native.sh"
fi

exec "${binary}" "$@"
