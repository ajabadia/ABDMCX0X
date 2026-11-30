/**
 * ABDMCX0X -- McxChordModel.ts
 * Pure TypeScript musical model for scales, 29 chord qualities, voicings, strum & 16-pad chord memory.
 * Mirrors C++ McxChordEngine. Strictly < 195 lines. 0 #hex colors.
 */

export const SCALE_NAMES = [
  'Major', 'Minor', 'HarmonicMinor', 'MelodicMinor',
  'MajorPentatonic', 'MinorPentatonic', 'Blues',
  'Dorian', 'Mixolydian', 'Lydian',
] as const;
export type McxScaleType = (typeof SCALE_NAMES)[number];

export const SCALE_INTERVALS: Record<McxScaleType, readonly number[]> = {
  Major: [0, 2, 4, 5, 7, 9, 11],
  Minor: [0, 2, 3, 5, 7, 8, 10],
  HarmonicMinor: [0, 2, 3, 5, 7, 8, 11],
  MelodicMinor: [0, 2, 3, 5, 7, 9, 11],
  MajorPentatonic: [0, 2, 4, 7, 9],
  MinorPentatonic: [0, 3, 5, 7, 10],
  Blues: [0, 3, 5, 6, 7, 10],
  Dorian: [0, 2, 3, 5, 7, 9, 10],
  Mixolydian: [0, 2, 4, 5, 7, 9, 10],
  Lydian: [0, 2, 4, 6, 7, 9, 11],
};

export const CHORD_QUALITY_NAMES = [
  'Major', 'Minor', 'Dim', 'Flat5', 'Aug', 'Sus4', 'Sus2',
  'Maj7', 'Min7', 'Dom7', 'Maj6', 'Min6', 'Maj9', 'Min9', 'Dom7#9',
  'HalfDim7', 'Dom9', 'Add9', 'Add11', 'Min11', 'Sus4_7', 'MinMaj7',
  'Maj13', 'Six9', 'Dom7b9', 'Dom7Alt', 'Maj7#11', 'Dom13', 'Dim7',
] as const;
export type McxChordQuality = (typeof CHORD_QUALITY_NAMES)[number];

export const QUALITY_INTERVALS: Record<McxChordQuality, readonly number[]> = {
  Major: [0, 4, 7], Minor: [0, 3, 7], Dim: [0, 3, 6], Flat5: [0, 4, 6],
  Aug: [0, 4, 8], Sus4: [0, 5, 7], Sus2: [0, 2, 7], Maj7: [0, 4, 7, 11],
  Min7: [0, 3, 7, 10], Dom7: [0, 4, 7, 10], Maj6: [0, 4, 7, 9], Min6: [0, 3, 7, 9],
  Maj9: [0, 4, 7, 11, 14], Min9: [0, 3, 7, 10, 14], 'Dom7#9': [0, 4, 7, 10, 15],
  HalfDim7: [0, 3, 6, 10], Dom9: [0, 4, 7, 10, 14], Add9: [0, 4, 7, 14],
  Add11: [0, 4, 7, 17], Min11: [0, 3, 7, 10, 14, 17], Sus4_7: [0, 5, 7, 10],
  MinMaj7: [0, 3, 7, 11], Maj13: [0, 4, 7, 11, 14, 21], Six9: [0, 4, 7, 9, 14],
  Dom7b9: [0, 4, 7, 10, 13], Dom7Alt: [0, 4, 8, 10, 13], 'Maj7#11': [0, 4, 7, 11, 18],
  Dom13: [0, 4, 7, 10, 14, 21], Dim7: [0, 3, 6, 9],
};

export type McxChordVoicing = 'Close' | 'Open' | 'Inversion1' | 'Inversion2';
export type McxStrumDirection = 'Down' | 'Up' | 'Alternate';

export interface McxChordDef {
  rootMidi: number; scale: McxScaleType; degree: number;
  quality: McxChordQuality; voicing: McxChordVoicing; inversion: number;
}
export interface McxStrumParams {
  direction: McxStrumDirection; spacingMs: number; humanizeMs: number;
  velocitySpread: number; bpm: number;
}
export interface McxStrummedNote {
  note: number; velocity: number; delayMs: number; delayTicks: number;
}
export interface McxChordSlot {
  padIndex: number; label: string; def: McxChordDef; notes: number[]; valid: boolean;
}

const NOTE_NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];

export function noteName(midi: number): string {
  return `${NOTE_NAMES[((midi % 12) + 12) % 12]}${Math.floor(midi / 12) - 1}`;
}

export function generateChordNotes(def: McxChordDef): number[] {
  const intervals = QUALITY_INTERVALS[def.quality] || QUALITY_INTERVALS.Major;
  let notes = intervals.map((intv) => Math.max(0, Math.min(127, def.rootMidi + intv)));
  if (def.voicing === 'Open' && notes.length >= 3) {
    notes[1] += 12; notes.sort((a, b) => a - b);
  }
  const inv = def.inversion + (def.voicing === 'Inversion1' ? 1 : def.voicing === 'Inversion2' ? 2 : 0);
  for (let i = 0; i < inv && notes.length > 0; ++i) {
    const lowest = notes.shift()!;
    notes.push(Math.min(127, lowest + 12));
    notes.sort((a, b) => a - b);
  }
  return [...new Set(notes.map((n) => Math.max(0, Math.min(127, n))))];
}

export function strumChord(notes: number[], params: McxStrumParams, baseVel = 100, isAltUp = false): McxStrummedNote[] {
  if (notes.length === 0) return [];
  const up = params.direction === 'Up' || (params.direction === 'Alternate' && isAltUp);
  const ordered = up ? [...notes].reverse() : [...notes];
  const ticksPerMs = (params.bpm / 60000) * 96;
  return ordered.map((note, idx) => {
    const jitter = params.humanizeMs ? (Math.sin(idx * 1.618) * params.humanizeMs) : 0;
    const delayMs = Math.max(0, Math.round(idx * params.spacingMs + jitter));
    const delayTicks = Math.max(0, Math.round(delayMs * ticksPerMs));
    const velSpread = params.velocitySpread ? Math.round(Math.cos(idx) * params.velocitySpread * baseVel) : 0;
    const velocity = Math.max(1, Math.min(127, baseVel + velSpread));
    return { note, velocity, delayMs, delayTicks };
  });
}

const DIATONIC_7THS_MAJOR: McxChordQuality[] = ['Maj7', 'Min7', 'Min7', 'Maj7', 'Dom7', 'Min7', 'HalfDim7'];
const DIATONIC_7THS_MINOR: McxChordQuality[] = ['Min7', 'HalfDim7', 'Maj7', 'Min7', 'Min7', 'Maj7', 'Dom7'];

export function qualityForDegree(scale: McxScaleType, degree1Based: number): McxChordQuality {
  const deg0 = (degree1Based - 1) % 7;
  if (scale === 'Major' || scale === 'MajorPentatonic' || scale === 'Lydian') return DIATONIC_7THS_MAJOR[deg0] ?? 'Major';
  if (scale === 'HarmonicMinor') return deg0 === 4 ? 'Dom7' : deg0 === 6 ? 'Dim7' : (DIATONIC_7THS_MINOR[deg0] ?? 'Minor');
  return DIATONIC_7THS_MINOR[deg0] ?? 'Minor';
}

export function inferChordQuality(notes: number[]): { root: number; quality: McxChordQuality } {
  if (notes.length === 0) return { root: 60, quality: 'Major' };
  const sorted = [...notes].sort((a, b) => a - b);
  const root = sorted[0];
  const relative = [...new Set(sorted.map((n) => (n - root) % 12))].sort((a, b) => a - b);
  let bestQ: McxChordQuality = 'Major', maxMatches = -1;
  for (const q of CHORD_QUALITY_NAMES) {
    const qRel = QUALITY_INTERVALS[q].map((i) => i % 12);
    const matches = relative.filter((r) => qRel.includes(r)).length;
    if (matches > maxMatches) { maxMatches = matches; bestQ = q; }
  }
  return { root, quality: bestQ };
}

export class McxChordMemoryBank {
  private slots: McxChordSlot[] = Array.from({ length: 16 }, (_, i) => ({
    padIndex: i, label: `PAD ${i + 1}`,
    def: { rootMidi: 60, scale: 'Major', degree: (i % 7) + 1, quality: qualityForDegree('Major', (i % 7) + 1), voicing: 'Close', inversion: 0 },
    notes: [], valid: false,
  }));

  constructor(scale: McxScaleType = 'Major', rootMidi = 60) { this.initDiatonic(scale, rootMidi); }

  public initDiatonic(scale: McxScaleType, rootMidi: number): void {
    const intervals = SCALE_INTERVALS[scale] || SCALE_INTERVALS.Major;
    this.slots.forEach((s, i) => {
      const deg = (i % intervals.length) + 1, oct = Math.floor(i / intervals.length);
      const root = Math.min(127, rootMidi + intervals[deg - 1] + oct * 12);
      const q = qualityForDegree(scale, deg);
      s.def = { rootMidi: root, scale, degree: deg, quality: q, voicing: 'Close', inversion: 0 };
      s.notes = generateChordNotes(s.def);
      s.label = `${noteName(root)} ${q}`;
      s.valid = true;
    });
  }

  public getSlot(pad: number): McxChordSlot | undefined { return this.slots[pad]; }
  public setSlotDef(pad: number, def: McxChordDef): void {
    const s = this.slots[pad]; if (!s) return;
    s.def = { ...def }; s.notes = generateChordNotes(s.def);
    s.label = `${noteName(def.rootMidi)} ${def.quality}`; s.valid = true;
  }
  public captureNotes(pad: number, notes: number[]): void {
    const s = this.slots[pad]; if (!s || notes.length === 0) return;
    const { root, quality } = inferChordQuality(notes);
    s.notes = [...notes].sort((a, b) => a - b);
    s.def = { rootMidi: root, scale: 'Major', degree: 1, quality, voicing: 'Close', inversion: 0 };
    s.label = `${noteName(root)} ${quality}*`; s.valid = true;
  }
}
