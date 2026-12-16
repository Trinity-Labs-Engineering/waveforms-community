/** DSP contract shared with Guitarix gx_artemis_eq.h. RBJ biquads:
 * https://www.w3.org/TR/audio-eq-cookbook/ */
export const ARTEMIS_EQ_BANDS = 16;
export type ArtemisEqShape = 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7;
export interface ArtemisEqBand { enabled: number; frequency: number; gain: number; q: number; shape: number }
export const defaultEqBand = (): ArtemisEqBand => ({ enabled: 0, frequency: 1000, gain: 0, q: 1, shape: 0 });
const bounded = (n: number, lo: number, hi: number, fallback: number) => Number.isFinite(n) ? Math.max(lo, Math.min(hi, n)) : fallback;
const shapeId = (shape: number) => Math.round(bounded(shape, 0, 7, 0));
export const isArtemisEqCut = (shape: number) => [3, 4, 6, 7].includes(shapeId(shape));
export const artemisEqUsesGain = (shape: number) => shapeId(shape) < 3;
// Qs of the four biquads of an eighth-order Butterworth filter.
const butterworthQ = [0.5097955791041592, 0.6013448869350453, 0.8999762231364156, 2.562915447741506];

/** Unnormalised RBJ coefficients for one biquad section of the band. */
export function artemisEqCoefficients(band: ArtemisEqBand, sampleRate: number, section = 0) {
  const gain = bounded(band.gain, -24, 24, 0);
  const shape = shapeId(band.shape);
  if (!Number.isFinite(band.enabled) || band.enabled < .5 || (gain === 0 && shape < 3)) return [1, 0, 0, 1, 0, 0];
  const rate = bounded(sampleRate, 8000, 384000, 48000);
  const f = bounded(band.frequency, 20, Math.min(20000, rate * .49), 1000);
  const q = bounded(band.q, .1, 18, 1);
  const w = 2 * Math.PI * f / rate, c = Math.cos(w);
  const sectionQ = shape >= 6 ? butterworthQ[section] * (section === 0 ? q * Math.SQRT2 : 1) : q;
  let alpha = Math.sin(w) / (2 * sectionQ);
  if (shape === 5) return [1, -2 * c, 1, 1 + alpha, -2 * c, 1 - alpha];
  if (shape >= 3) {
    const highPass = shape === 3 || shape === 6;
    const b0 = (highPass ? 1 + c : 1 - c) / 2;
    return [b0, (highPass ? -2 : 2) * b0, b0, 1 + alpha, -2 * c, 1 - alpha];
  }
  const a = 10 ** (gain / 40);
  if (shape === 0) return [1 + alpha * a, -2 * c, 1 - alpha * a, 1 + alpha / a, -2 * c, 1 - alpha / a];
  const slope = q / (q + .5);
  alpha = Math.sin(w) * .5 * Math.sqrt((a + 1/a) * (1/slope - 1) + 2);
  const r = 2 * Math.sqrt(a) * alpha, sum = a + 1, diff = a - 1;
  return shape === 1
    ? [a*(sum-diff*c+r), 2*a*(diff-sum*c), a*(sum-diff*c-r), sum+diff*c+r, -2*(diff+sum*c), sum+diff*c-r]
    : [a*(sum+diff*c+r), -2*a*(diff+sum*c), a*(sum+diff*c-r), sum-diff*c+r, 2*(diff-sum*c), sum-diff*c-r];
}
function activeSections(bands: ArtemisEqBand[], rate: number) {
  return bands.flatMap(band => {
    if (!(band.enabled >= .5) || (band.gain === 0 && artemisEqUsesGain(band.shape))) return [];
    const shape = shapeId(band.shape);
    const count = shape >= 6 ? 4 : 1;
    return Array.from({length: count}, (_, i) => ({
      coefficients: artemisEqCoefficients(band, rate, i), notch: shape === 5,
    }));
  });
}

function responseDb(frequency: number, filters: ReturnType<typeof activeSections>, rate: number) {
  const w = 2 * Math.PI * Math.min(rate * .499, Math.max(0, frequency)) / rate;
  const c = Math.cos(w), s = Math.sin(w);
  return filters.reduce((total, { coefficients: [b0,b1,b2,a0,a1,a2], notch }) => {
    // Rotate the biquad polynomials by exp(j*w). Magnitude is unchanged and
    // the notch numerator cancels exactly when w equals the design frequency.
    const numerator = ((b0+b2)*c+b1)**2 + ((b0-b2)*s)**2;
    const denominator = ((a0+a2)*c+a1)**2 + ((a0-a2)*s)**2;
    return total + 10*Math.log10((notch ? numerator : Math.max(1e-30,numerator))/Math.max(1e-30,denominator));
  }, 0);
}

export function artemisEqResponseDb(frequency: number, bands: ArtemisEqBand[], sampleRate = 48000): number {
  const rate = bounded(sampleRate, 8000, 384000, 48000);
  return responseDb(frequency, activeSections(bands, rate), rate);
}

function graphFrequencies(points: number) {
  const count = Math.max(2, Math.min(4096, Math.round(points)));
  return Array.from({length: count}, (_, i) => 20 * 1000 ** (i / (count - 1)));
}

export function artemisEqResponseCurve(bands: ArtemisEqBand[], sampleRate = 48000, points = 401): number[] {
  const rate = bounded(sampleRate, 8000, 384000, 48000);
  const filters = activeSections(bands, rate);
  return graphFrequencies(points).map(hz => responseDb(hz, filters, rate));
}

/** Include the exact null even when a narrow notch falls between graph pixels. */
export function artemisEqResponsePoints(bands: ArtemisEqBand[], sampleRate = 48000, points = 401) {
  const rate = bounded(sampleRate, 8000, 384000, 48000);
  const filters = activeSections(bands, rate);
  const frequencies = graphFrequencies(points);
  const gridLength = frequencies.length;
  for (const band of bands) {
    if (band.enabled >= .5 && shapeId(band.shape) === 5)
      frequencies.push(bounded(band.frequency, 20, Math.min(20000, rate * .49), 1000));
  }
  if (frequencies.length > gridLength) frequencies.sort((a, b) => a - b);
  return frequencies.map(hz => ({ hz, db: responseDb(hz, filters, rate) }));
}
