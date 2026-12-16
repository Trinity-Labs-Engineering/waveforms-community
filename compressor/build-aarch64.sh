#!/usr/bin/env bash
set -euo pipefail

compressor_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
sysroot="${ARTEMIS_ARM64_SYSROOT:-${ARM_SYSROOT:-${PI_SYSROOT:-/opt/pi-sysroot}}}"
build_dir="${COMPRESSOR_ARM64_BUILD_DIR:-${compressor_dir}/build-aarch64-cross}"

if [[ ! -d "${sysroot}/usr/include" ]]; then
  echo "ARM64 sysroot not found at ${sysroot}." >&2
  echo "Set ARTEMIS_ARM64_SYSROOT to a synced device sysroot." >&2
  exit 1
fi

cmake \
  -S "${compressor_dir}" \
  -B "${build_dir}" \
  -G Ninja \
  -DCMAKE_BUILD_TYPE="${CMAKE_BUILD_TYPE:-Release}" \
  -DCMAKE_TOOLCHAIN_FILE="${compressor_dir}/cmake/linux-aarch64.cmake" \
  -DPI_SYSROOT="${sysroot}" \
  -DJUCE_ENABLE_MODULE_SOURCE_GROUPS=OFF
cmake --build "${build_dir}" --target compressor_meter_Standalone --parallel "${JOBS:-8}"

standalone="${build_dir}/compressor_meter_artefacts/${CMAKE_BUILD_TYPE:-Release}/Standalone/Artemis Compressor"
file "${standalone}"
if [[ "$(file "${standalone}")" != *"ARM aarch64"* ]]; then
  echo "Architecture check failed for ${standalone}." >&2
  exit 1
fi

bin_dir="${compressor_dir}/bin"
cmake -E make_directory "${bin_dir}"
cmake -E copy "${standalone}" "${bin_dir}/Artemis Compressor"
echo "Built and staged Artemis Compressor ARM64 binary at ${bin_dir}/Artemis Compressor"
