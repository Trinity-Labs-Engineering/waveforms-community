# Artemis Waveforms

[Contributing](CONTRIBUTING.md) · [Software licence and exceptions](COPYING/COMMUNITY.md)

Shared React waveform presentation for Artemis OS applications.

The initial `StereoWaveform` implementation is the signed stereo envelope
used by Houston's recorder8 surface. It deliberately owns its styling so the
same telemetry renders consistently in Houston, Groovebox, and future apps.

```tsx
import { StereoWaveform } from '@artemis-os/waveforms';

<StereoWaveform
  left={[[-0.4, 0.6], [-0.2, 0.8]]}
  right={[[-0.5, 0.3], [-0.7, 0.9]]}
  playhead={0.5}
/>
```

Envelope points are `[minimum, maximum]` pairs with samples normalised to
`-1..1`. Point arrays are stretched across the available width. recorder8's
fixed-size envelope compaction therefore produces the intended lensing effect
as a recording grows.

## Spectrum analyser

### Guitarix telemetry for Artemis EQ

Houston's Artemis EQ reads Guitarix directly. The resident Guitarix process
serves the existing version 2 stereo spectrum format at
`http://127.0.0.1:<rpc-port + 10000>/spectrum` (normally 17000 for VL-1 and
17001 for VL-2). `/health` identifies `guitarix-spectrum`. Rebuild Guitarix
with `cd ../guitarix/trunk && ./waf build` to enable this endpoint; the EQ
surface does not launch the standalone analyser below.

Guitarix taps the final stereo output of the selected virtual loop. A bounded
single-producer queue copies samples only while a viewer is polling. A separate
normal-priority worker computes a 4,096-point Hann FFT and serves 384 log-spaced
points per channel, with updates capped at about 60 Hz. No FFT, sockets,
allocation, locks, or worker waits run in the JACK callback. Queue overflow drops
telemetry; polling expires after two seconds. Capture and the worker survive
preset changes and do not participate in preset transactions or JACK routing.
If callbacks stop, the display clears after 250 ms rather than holding a stale
peak. Spectrum failure leaves EQ editing available.

`artemisEq.ts` is the display-side counterpart of Guitarix's
`gx_artemis_eq.h`: 16 optional bands, 20–20,000 Hz, ±24 dB, Q 0.1–18,
and eight shapes. IDs 0–4 are bell, low shelf, high shelf, low cut and high cut.
IDs 5–7 are notch, 4x low cut and 4x high cut. The plot uses the reported sample
rate and the engine's Nyquist clamp. The notch has a zero at its centre frequency
and higher Q narrows its width. The plot samples this centre explicitly.
Low and high cuts use one biquad for 12 dB/octave or four for 48 dB/octave.
At Q ≈ 0.707 both slopes have a Butterworth response. For either slope the
magnitude at the cutoff equals Q. Only bells and shelves use the gain setting.
Shelf steepness follows `S = Q / (Q + 0.5)`.

### Standalone analyser

`spectrum/` contains the passive Artemis Spectrum JUCE plug-in (Standalone,
LV2, and VST3). It analyses the left and right inputs independently with an
8,192-point Hann-windowed FFT on a worker thread and serves 384 logarithmic
display points per channel at
`http://127.0.0.1:7716/spectrum`. The audio callback only copies samples into a
lock-free FIFO and the plug-in passes audio through unchanged. A 512-sample hop
updates the analysis about every 10.7 ms at 48 kHz. The analyser and UI cover
the audible 20 Hz–20 kHz range; FFT bins outside that range are excluded from
both the displayed magnitudes and peak-frequency reporting. Frequencies above
the current sample rate's Nyquist limit are reported at the noise floor.
The standalone host explicitly clears JUCE's feedback-protection mute on every
launch, so its selected capture/JACK inputs are analysed immediately.

To build the standalone plug-in for the current machine and run its native
analyzer test:

```bash
npm run spectrum:build
```

Cross-build the standalone analyser used by Houston for the device with the
synced ARM64 sysroot (defaults to `/opt/pi-sysroot`):

```bash
npm run spectrum:build:aarch64
# or: ARTEMIS_ARM64_SYSROOT=/path/to/sysroot npm run spectrum:build:aarch64
```

The cross-build verifies the executable architecture and stages the successful
standalone build at `spectrum/bin/Artemis Spectrum`.

On an ARM64 device after pulling, `npm run spectrum:native` builds natively on
first launch when no ignored build artifact exists, then starts the unmuted
analyser service on port 7716.

To launch the native input and the spectrum-only React kiosk together:

```bash
npm run spectrum:kiosk:all
```

The runner opens Chromium in kiosk mode when available, or prints the local
URL. Use the standalone plug-in's audio settings to select an input (or connect
its JACK ports), and make sure input muting is disabled. The UI endpoint can be
overridden with `?endpoint=http://host:port/spectrum`; the native bind address
and port use `SPECTRUM_HTTP_HOST` and `SPECTRUM_HTTP_PORT`.

## Compressor meter

`compressor/` contains the optional standalone JUCE monitor. Houston's
dynamics panels read the selected processor's input, output and gain reduction
from Guitarix. The standalone monitor calculates one RMS detector value per audio block, smooths
that value with the Compressor's attack and release settings, and exposes the
matching soft-knee transfer result and gain reduction at
`http://127.0.0.1:7717/compressor`. Parameter updates are accepted at
`POST /parameters`. The standalone monitor passes its input through unchanged.

Build and test it on the current machine with:

```bash
npm run compressor:build
```

The device binary can be cross-built and staged at
`compressor/bin/Artemis Compressor` with:

```bash
npm run compressor:build:aarch64
```

## Licence and acknowledgements

[Licence, credits and third-party terms](COPYING/README.md)
