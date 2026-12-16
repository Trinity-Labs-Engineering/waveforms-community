#!/usr/bin/env bash
set -euo pipefail

compressor_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
host_arch="$(uname -m)"
build_dir="${COMPRESSOR_BUILD_DIR:-${compressor_dir}/build-${host_arch}}"

cmake -S "${compressor_dir}" -B "${build_dir}" -G Ninja -DCMAKE_BUILD_TYPE="${CMAKE_BUILD_TYPE:-Release}"
cmake --build "${build_dir}" --target compressor_meter_Standalone compressor_meter_tests --parallel "${JOBS:-8}"
ctest --test-dir "${build_dir}" --output-on-failure

binary="${build_dir}/compressor_meter_artefacts/${CMAKE_BUILD_TYPE:-Release}/Standalone/Artemis Compressor"
file "${binary}"
echo "Built Artemis Compressor natively for ${host_arch} in ${build_dir}"
