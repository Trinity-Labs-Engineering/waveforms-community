#!/usr/bin/env bash
set -euo pipefail

waveforms_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
native_pid=""
ui_pid=""

cleanup() {
  [[ -z "${ui_pid}" ]] || kill "${ui_pid}" 2>/dev/null || true
  [[ -z "${native_pid}" ]] || kill "${native_pid}" 2>/dev/null || true
}
trap cleanup EXIT INT TERM

"${waveforms_dir}/spectrum/run-native.sh" &
native_pid=$!

if [[ ! -d "${waveforms_dir}/node_modules" ]]; then
  npm --prefix "${waveforms_dir}" install
fi

npm --prefix "${waveforms_dir}" run spectrum:kiosk -- --host 127.0.0.1 &
ui_pid=$!

url="http://127.0.0.1:4174"
for _ in {1..50}; do
  if curl --silent --fail "${url}" >/dev/null; then break; fi
  sleep 0.1
done

if [[ -n "${SPECTRUM_KIOSK_BROWSER:-}" ]]; then
  "${SPECTRUM_KIOSK_BROWSER}" --kiosk "${url}"
elif command -v chromium >/dev/null 2>&1; then
  chromium --kiosk "${url}"
elif command -v chromium-browser >/dev/null 2>&1; then
  chromium-browser --kiosk "${url}"
else
  echo "Spectrum kiosk ready at ${url} (set SPECTRUM_KIOSK_BROWSER to launch a kiosk browser)."
  wait "${ui_pid}"
fi
