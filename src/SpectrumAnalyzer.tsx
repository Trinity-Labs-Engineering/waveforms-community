import { useEffect, useRef, useState } from 'react';

import './spectrum.css';

export const SPECTRUM_MIN_FREQUENCY = 20;
export const SPECTRUM_MAX_FREQUENCY = 20_000;
export const SPECTRUM_FLOOR_DB = -96;

export type SpectrumChannelMode = 'left' | 'right' | 'both';

export interface SpectrumChannelFrame {
  magnitudesDb: number[];
  peakFrequencyHz: number;
  peakDb: number;
}

export interface SpectrumFrame {
  version: number;
  sequence: number;
  sampleRate: number;
  fftSize: number;
  minFrequency: number;
  maxFrequency: number;
  frequencies: number[];
  left: SpectrumChannelFrame;
  right: SpectrumChannelFrame;
}

export interface SpectrumAnalyzerProps {
  endpoint?: string;
  className?: string;
  pollIntervalMs?: number;
  channelMode?: SpectrumChannelMode;
  onFrame?: (frame: SpectrumFrame) => void;
  plotInsets?: { top: number; bottom: number };
  showGrid?: boolean;
}

interface SpectrumApiPayload {
  version?: unknown;
  sequence?: unknown;
  sample_rate?: unknown;
  fft_size?: unknown;
  min_frequency?: unknown;
  max_frequency?: unknown;
  frequencies?: unknown;
  left_magnitudes_db?: unknown;
  right_magnitudes_db?: unknown;
  left_peak_frequency_hz?: unknown;
  left_peak_db?: unknown;
  right_peak_frequency_hz?: unknown;
  right_peak_db?: unknown;
  // Version 1 frames contained one channel made by averaging both inputs.
  magnitudes_db?: unknown;
  peak_frequency_hz?: unknown;
  peak_db?: unknown;
}

const DEFAULT_ENDPOINT = 'http://127.0.0.1:7716/spectrum';
const FREQUENCY_LABELS = [20, 50, 100, 200, 500, 1_000, 2_000, 5_000, 10_000, 20_000];
const DB_LABELS = [0, -12, -24, -36, -48, -60, -72, -84, -96];

function finiteNumber(value: unknown, fallback: number): number {
  return typeof value === 'number' && Number.isFinite(value) ? value : fallback;
}

function finiteArray(value: unknown): number[] {
  if (!Array.isArray(value)) return [];
  return value.map((item) => finiteNumber(item, SPECTRUM_FLOOR_DB));
}

export function normaliseSpectrumFrame(payload: SpectrumApiPayload): SpectrumFrame | null {
  const frequencies = finiteArray(payload.frequencies);
  const legacyMagnitudes = finiteArray(payload.magnitudes_db);
  const nativeLeft = finiteArray(payload.left_magnitudes_db);
  const nativeRight = finiteArray(payload.right_magnitudes_db);
  const leftMagnitudes = nativeLeft.length > 0 ? nativeLeft : legacyMagnitudes;
  const rightMagnitudes = nativeRight.length > 0 ? nativeRight : legacyMagnitudes;
  if (frequencies.length === 0
    || frequencies.length !== leftMagnitudes.length
    || frequencies.length !== rightMagnitudes.length) return null;

  return {
    version: finiteNumber(payload.version, 1),
    sequence: finiteNumber(payload.sequence, 0),
    sampleRate: finiteNumber(payload.sample_rate, 0),
    fftSize: finiteNumber(payload.fft_size, 0),
    minFrequency: finiteNumber(payload.min_frequency, SPECTRUM_MIN_FREQUENCY),
    maxFrequency: finiteNumber(payload.max_frequency, SPECTRUM_MAX_FREQUENCY),
    frequencies,
    left: {
      magnitudesDb: leftMagnitudes,
      peakFrequencyHz: finiteNumber(payload.left_peak_frequency_hz,
        finiteNumber(payload.peak_frequency_hz, 0)),
      peakDb: finiteNumber(payload.left_peak_db,
        finiteNumber(payload.peak_db, SPECTRUM_FLOOR_DB)),
    },
    right: {
      magnitudesDb: rightMagnitudes,
      peakFrequencyHz: finiteNumber(payload.right_peak_frequency_hz,
        finiteNumber(payload.peak_frequency_hz, 0)),
      peakDb: finiteNumber(payload.right_peak_db,
        finiteNumber(payload.peak_db, SPECTRUM_FLOOR_DB)),
    },
  };
}

export function spectrumX(frequency: number, width: number): number {
  const safeFrequency = Math.max(SPECTRUM_MIN_FREQUENCY, Math.min(SPECTRUM_MAX_FREQUENCY, frequency));
  return (Math.log(safeFrequency / SPECTRUM_MIN_FREQUENCY)
    / Math.log(SPECTRUM_MAX_FREQUENCY / SPECTRUM_MIN_FREQUENCY)) * width;
}

function formatFrequency(frequency: number): string {
  return frequency >= 1_000 ? `${frequency / 1_000}k` : String(frequency);
}

function drawSpectrum(
  context: CanvasRenderingContext2D,
  width: number,
  height: number,
  frame: SpectrumFrame | null,
  elapsedSeconds: number,
  channelMode: SpectrumChannelMode,
  plotInsets?: { top: number; bottom: number },
  showGrid = true,
) {
  context.clearRect(0, 0, width, height);
  const top = plotInsets?.top ?? 28;
  const bottom = height - (plotInsets?.bottom ?? 38);
  const chartHeight = Math.max(1, bottom - top);

  const backdrop = context.createLinearGradient(0, 0, 0, height);
  backdrop.addColorStop(0, '#08131b');
  backdrop.addColorStop(0.48, '#03090e');
  backdrop.addColorStop(1, '#010406');
  context.fillStyle = backdrop;
  context.fillRect(0, 0, width, height);

  context.save();
  context.font = '600 11px system-ui, sans-serif';
  context.textBaseline = 'middle';
  if (showGrid) DB_LABELS.forEach((db) => {
    const y = top + (-db / -SPECTRUM_FLOOR_DB) * chartHeight;
    context.strokeStyle = db === 0 ? 'rgba(255,255,255,.18)' : 'rgba(159,224,255,.075)';
    context.lineWidth = 1;
    context.beginPath();
    context.moveTo(0, Math.round(y) + 0.5);
    context.lineTo(width, Math.round(y) + 0.5);
    context.stroke();
    context.fillStyle = 'rgba(210,237,248,.38)';
    context.fillText(`${db}`, 8, y - 8);
  });

  if (showGrid) FREQUENCY_LABELS.forEach((frequency) => {
    const x = spectrumX(frequency, width);
    context.strokeStyle = 'rgba(159,224,255,.07)';
    context.beginPath();
    context.moveTo(Math.round(x) + 0.5, top);
    context.lineTo(Math.round(x) + 0.5, bottom);
    context.stroke();
    context.fillStyle = 'rgba(210,237,248,.48)';
    context.textAlign = frequency === SPECTRUM_MIN_FREQUENCY
      ? 'left'
      : frequency === SPECTRUM_MAX_FREQUENCY ? 'right' : 'center';
    context.fillText(formatFrequency(frequency), x, bottom + 22);
  });
  context.restore();

  if (!frame) {
    const glow = 0.12 + Math.sin(elapsedSeconds * 2.2) * 0.035;
    context.fillStyle = `rgba(115, 225, 255, ${glow})`;
    context.font = '700 13px system-ui, sans-serif';
    context.textAlign = 'center';
    context.fillText('WAITING FOR SPECTRUM SERVICE', width / 2, height / 2);
    return;
  }

  const drawChannel = (
    channel: SpectrumChannelFrame,
    color: string,
    fillTop: string,
    glow: string,
  ) => {
    const points = frame.frequencies.map((frequency, index) => ({
      x: spectrumX(frequency, width),
      y: top + (Math.max(SPECTRUM_FLOOR_DB, Math.min(0, channel.magnitudesDb[index]))
        / SPECTRUM_FLOOR_DB) * chartHeight,
    }));
    if (points.length < 2) return;

    const fill = context.createLinearGradient(0, top, 0, bottom);
    fill.addColorStop(0, fillTop);
    fill.addColorStop(1, 'rgba(1, 4, 6, .015)');
    context.beginPath();
    context.moveTo(points[0].x, bottom);
    points.forEach(({ x, y }) => context.lineTo(x, y));
    context.lineTo(points.at(-1)?.x ?? width, bottom);
    context.closePath();
    context.fillStyle = fill;
    context.fill();

    context.save();
    context.beginPath();
    points.forEach(({ x, y }, index) => index === 0 ? context.moveTo(x, y) : context.lineTo(x, y));
    context.lineJoin = 'round';
    context.lineCap = 'round';
    context.shadowColor = glow;
    context.shadowBlur = 14;
    context.strokeStyle = glow;
    context.lineWidth = 5;
    context.stroke();
    context.shadowBlur = 0;
    context.strokeStyle = color;
    context.lineWidth = 2;
    context.stroke();
    context.restore();
  };

  if (channelMode === 'left' || channelMode === 'both') {
    drawChannel(frame.left, '#55c9ff', 'rgba(52, 180, 255, .34)', 'rgba(65, 215, 255, .48)');
  }
  if (channelMode === 'right' || channelMode === 'both') {
    drawChannel(frame.right, '#ff5b64', 'rgba(255, 68, 78, .28)', 'rgba(255, 75, 85, .44)');
  }
}

export function SpectrumAnalyzer({
  endpoint = DEFAULT_ENDPOINT,
  className = '',
  pollIntervalMs = 40,
  channelMode = 'both',
  onFrame,
  plotInsets,
  showGrid = true,
}: SpectrumAnalyzerProps) {
  const onFrameRef = useRef(onFrame);
  onFrameRef.current = onFrame;
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const frameRef = useRef<SpectrumFrame | null>(null);
  const [connected, setConnected] = useState(false);
  const [frame, setFrame] = useState<SpectrumFrame | null>(null);

  useEffect(() => {
    let disposed = false;
    let timer = 0;
    const controller = new AbortController();
    const poll = async () => {
      try {
        const response = await fetch(endpoint, { cache: 'no-store', signal: controller.signal });
        if (!response.ok) throw new Error(`Spectrum service returned ${response.status}`);
        const nextFrame = normaliseSpectrumFrame(await response.json() as SpectrumApiPayload);
        if (!nextFrame) throw new Error('Invalid spectrum frame');
        if (nextFrame && !disposed) {
          frameRef.current = nextFrame;
          setFrame(nextFrame);
          setConnected(true);
          onFrameRef.current?.(nextFrame);
        }
      } catch {
        if (!disposed) { setConnected(false); frameRef.current = null; setFrame(null); }
      } finally {
        if (!disposed) timer = window.setTimeout(poll, pollIntervalMs);
      }
    };
    void poll();
    return () => {
      disposed = true;
      controller.abort();
      window.clearTimeout(timer);
    };
  }, [endpoint, pollIntervalMs]);

  useEffect(() => {
    const canvas = canvasRef.current;
    if (!canvas) return;
    let animationFrame = 0;
    const startedAt = performance.now();
    const render = (now: number) => {
      const rect = canvas.getBoundingClientRect();
      const ratio = Math.min(2, window.devicePixelRatio || 1);
      const pixelWidth = Math.max(1, Math.round(rect.width * ratio));
      const pixelHeight = Math.max(1, Math.round(rect.height * ratio));
      if (canvas.width !== pixelWidth || canvas.height !== pixelHeight) {
        canvas.width = pixelWidth;
        canvas.height = pixelHeight;
      }
      const context = canvas.getContext('2d');
      if (context) {
        context.setTransform(ratio, 0, 0, ratio, 0, 0);
        drawSpectrum(context, rect.width, rect.height, frameRef.current, (now - startedAt) / 1_000, channelMode, plotInsets, showGrid);
      }
      animationFrame = window.requestAnimationFrame(render);
    };
    animationFrame = window.requestAnimationFrame(render);
    return () => {
      window.cancelAnimationFrame(animationFrame);
    };
  }, [channelMode, plotInsets?.top, plotInsets?.bottom, showGrid]);

  const visibleChannels = channelMode === 'both' ? (['left', 'right'] as const) : ([channelMode] as const);

  return (
    <section className={`artemis-spectrum ${className}`.trim()} data-spectrum-connected={connected}>
      <canvas ref={canvasRef} aria-label="Live audio spectrum from 20 Hz to 20 kHz" />
      <div className="artemis-spectrum-readout" aria-live="polite">
        <span className={`artemis-spectrum-status ${connected ? 'is-connected' : ''}`}>
          {connected ? 'LIVE' : 'OFFLINE'}
        </span>
        <div className="artemis-spectrum-channel-readouts">
          {visibleChannels.map((channelName) => {
            const channel = frame?.[channelName];
            return (
              <span key={channelName} className={`artemis-spectrum-channel is-${channelName}`}>
                <b>{channelName === 'left' ? 'L' : 'R'}</b>
                <strong>{channel && channel.peakFrequencyHz > 0
                  ? `${Math.round(channel.peakFrequencyHz)} Hz` : '— Hz'}</strong>
                <small>{channel ? `${channel.peakDb.toFixed(1)} dBFS` : 'No signal'}</small>
              </span>
            );
          })}
        </div>
      </div>
      <div className="artemis-spectrum-meta">
        {frame ? `${Math.round(frame.sampleRate / 100) / 10} kHz · ${frame.fftSize.toLocaleString()} FFT` : 'Waiting for audio'}
      </div>
    </section>
  );
}
