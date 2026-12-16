#!/usr/bin/env bash
set -euo pipefail

compressor_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
host_arch="$(uname -m)"
build_dir="${COMPRESSOR_BUILD_DIR:-${compressor_dir}/build-${host_arch}}"
binary="${build_dir}/compressor_meter_artefacts/${CMAKE_BUILD_TYPE:-Release}/Standalone/Artemis Compressor"

if [[ ! -x "${binary}" ]]; then
  "${compressor_dir}/build-native.sh"
fi

exec "${binary}" "$@"
