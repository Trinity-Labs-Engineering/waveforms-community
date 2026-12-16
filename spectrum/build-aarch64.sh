#!/usr/bin/env bash
set -euo pipefail

spectrum_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
sysroot="${ARTEMIS_ARM64_SYSROOT:-${ARM_SYSROOT:-${PI_SYSROOT:-/opt/pi-sysroot}}}"
build_dir="${SPECTRUM_ARM64_BUILD_DIR:-${spectrum_dir}/build-aarch64-cross}"

if [[ ! -d "${sysroot}/usr/include" ]]; then
  echo "ARM64 sysroot not found at ${sysroot}." >&2
  echo "Set ARTEMIS_ARM64_SYSROOT to a synced device sysroot." >&2
  exit 1
fi

cmake \
  -S "${spectrum_dir}" \
  -B "${build_dir}" \
  -G Ninja \
  -DCMAKE_BUILD_TYPE="${CMAKE_BUILD_TYPE:-Release}" \
  -DCMAKE_TOOLCHAIN_FILE="${spectrum_dir}/cmake/linux-aarch64.cmake" \
  -DPI_SYSROOT="${sysroot}" \
  -DJUCE_ENABLE_MODULE_SOURCE_GROUPS=OFF
# Houston runs the standalone analyser service. LV2/VST3 manifest helpers are
# target executables and cannot run on the x86 build host during cross-builds.
cmake --build "${build_dir}" --target spectrum_Standalone --parallel "${JOBS:-8}"

standalone="${build_dir}/spectrum_artefacts/${CMAKE_BUILD_TYPE:-Release}/Standalone/Artemis Spectrum"
file "${standalone}"
if [[ "$(file "${standalone}")" != *"ARM aarch64"* ]]; then
  echo "Architecture check failed for ${standalone}." >&2
  exit 1
fi

bin_dir="${spectrum_dir}/bin"
cmake -E make_directory "${bin_dir}"
cmake -E copy "${standalone}" "${bin_dir}/Artemis Spectrum"

echo "Built and staged Artemis Spectrum ARM64 binary at ${bin_dir}/Artemis Spectrum"
