#!/usr/bin/env bash
set -euo pipefail

spectrum_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
host_arch="$(uname -m)"
build_dir="${SPECTRUM_BUILD_DIR:-${spectrum_dir}/build-${host_arch}}"

cmake -S "${spectrum_dir}" -B "${build_dir}" -G Ninja -DCMAKE_BUILD_TYPE="${CMAKE_BUILD_TYPE:-Release}"
cmake --build "${build_dir}" --target spectrum_Standalone spectrum_tests --parallel "${JOBS:-8}"
ctest --test-dir "${build_dir}" --output-on-failure

binary="${build_dir}/spectrum_artefacts/${CMAKE_BUILD_TYPE:-Release}/Standalone/Artemis Spectrum"
file "${binary}"
echo "Built Artemis Spectrum natively for ${host_arch} in ${build_dir}"
