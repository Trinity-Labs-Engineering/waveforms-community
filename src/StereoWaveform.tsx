import { useId } from 'react';

import './waveforms.css';

export type WaveformEnvelopePoint = [number, number];

export interface StereoWaveformProps {
  left: WaveformEnvelopePoint[];
  right: WaveformEnvelopePoint[];
  playhead: number;
  /** Display-only amplitude multipliers, applied around each channel's centre line. */
  leftGain?: number;
  rightGain?: number;
  className?: string;
  emptyLabel?: string;
}

function clampSample(value: number): number {
  return Math.max(-1, Math.min(1, Number.isFinite(value) ? value : 0));
}

function clampGain(value: number | undefined): number {
  if (value === undefined || !Number.isFinite(value)) return 1;
  return Math.max(0, Math.min(1, value));
}

export function waveformPath(points: WaveformEnvelopePoint[], minimumPeak = 0.018): string {
  if (points.length === 0) return '';

  const denominator = Math.max(1, points.length - 1);
  const upper = points.map((point, index) => {
    const x = (index / denominator) * 100;
    const peak = Math.max(0, clampSample(point[1]));
    return `${index === 0 ? 'M' : 'L'}${x.toFixed(3)},${(50 - Math.max(minimumPeak, peak) * 46).toFixed(3)}`;
  });
  const lower = [...points].reverse().map((point, reverseIndex) => {
    const index = points.length - reverseIndex - 1;
    const x = (index / denominator) * 100;
    const trough = Math.min(0, clampSample(point[0]));
    return `L${x.toFixed(3)},${(50 + Math.max(minimumPeak, Math.abs(trough)) * 46).toFixed(3)}`;
  });
  return `${upper.join(' ')} ${lower.join(' ')} Z`;
}

function WaveformChannel({
  channel,
  points,
  playhead,
  gain,
  gradientId,
}: {
  channel: 'L' | 'R';
  points: WaveformEnvelopePoint[];
  playhead: number;
  gain: number;
  gradientId: string;
}) {
  const clampedGain = clampGain(gain);
  // Scale a presentation-only copy rather than the SVG after it has been
  // painted. This lets the fixed waveform gradient reflect the attenuated
  // peak height (red at loud outer peaks, cyan near the centre line).
  const path = waveformPath(
    points.map(([trough, peak]) => [trough * clampedGain, peak * clampedGain]),
    0.018 * clampedGain,
  );
  const playheadPercent = Math.max(0, Math.min(100, playhead * 100));

  return (
    <div className="artemis-waveform-channel">
      <svg
        viewBox="0 0 100 100"
        preserveAspectRatio="none"
        aria-label={`${channel === 'L' ? 'Left' : 'Right'} channel waveform`}
      >
        <defs>
          <linearGradient id={gradientId} gradientUnits="userSpaceOnUse" x1="0" y1="0" x2="0" y2="100">
            <stop offset="0%" stopColor="#ef3340" />
            <stop offset="24%" stopColor="#ff8a38" />
            <stop offset="50%" stopColor="#18f0d0" />
            <stop offset="76%" stopColor="#ff8a38" />
            <stop offset="100%" stopColor="#ef3340" />
          </linearGradient>
          <filter id={`${gradientId}-glow`} x="-10%" y="-35%" width="120%" height="170%">
            <feGaussianBlur stdDeviation="1.15" result="blur" />
            <feMerge><feMergeNode in="blur" /><feMergeNode in="SourceGraphic" /></feMerge>
          </filter>
        </defs>
        <line className="artemis-waveform-centre" x1="0" y1="50" x2="100" y2="50" />
        {path ? (
          <>
            <path className="artemis-waveform-glow" d={path} fill={`url(#${gradientId})`} filter={`url(#${gradientId}-glow)`} />
            <path className="artemis-waveform-fill" d={path} fill={`url(#${gradientId})`} />
            <path className="artemis-waveform-edge" d={path} />
            <line className="artemis-waveform-playhead" x1={playheadPercent} y1="0" x2={playheadPercent} y2="100" />
          </>
        ) : null}
      </svg>
      <span>{channel}</span>
    </div>
  );
}

export function StereoWaveform({
  left,
  right,
  playhead,
  leftGain = 1,
  rightGain = 1,
  className = '',
  emptyLabel = 'Empty stereo track',
}: StereoWaveformProps) {
  const id = useId().replace(/:/g, '');
  const hasAudio = left.length > 0 || right.length > 0;

  return (
    <div className={`artemis-stereo-waveform ${className}`.trim()}>
      <div className="artemis-waveform-grid" aria-hidden="true" />
      {!hasAudio ? <div className="artemis-waveform-empty">{emptyLabel}</div> : null}
      <WaveformChannel channel="L" points={left} playhead={playhead} gain={leftGain} gradientId={`recorder-wave-${id}-l`} />
      <div className="artemis-waveform-divider" />
      <WaveformChannel channel="R" points={right} playhead={playhead} gain={rightGain} gradientId={`recorder-wave-${id}-r`} />
    </div>
  );
}
