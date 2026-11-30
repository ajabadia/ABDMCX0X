import { describe, expect, it } from 'vitest';
import {
  generateChordNotes,
  inferChordQuality,
  McxChordMemoryBank,
  noteName,
  qualityForDegree,
  strumChord,
} from './McxChordModel';

describe('McxChordModel (scales, 29 qualities, voicings, strum & memory)', () => {
  it('formats note names correctly', () => {
    expect(noteName(60)).toBe('C4');
    expect(noteName(69)).toBe('A4');
    expect(noteName(71)).toBe('B4');
  });

  it('generates triad and 7th chord notes accurately', () => {
    const cMaj = generateChordNotes({ rootMidi: 60, scale: 'Major', degree: 1, quality: 'Major', voicing: 'Close', inversion: 0 });
    expect(cMaj).toEqual([60, 64, 67]); // C4, E4, G4

    const cMaj7 = generateChordNotes({ rootMidi: 60, scale: 'Major', degree: 1, quality: 'Maj7', voicing: 'Close', inversion: 0 });
    expect(cMaj7).toEqual([60, 64, 67, 71]); // C4, E4, G4, B4

    const cMin9 = generateChordNotes({ rootMidi: 60, scale: 'Minor', degree: 1, quality: 'Min9', voicing: 'Close', inversion: 0 });
    expect(cMin9).toEqual([60, 63, 67, 70, 74]); // C4, Eb4, G4, Bb4, D5
  });

  it('handles inversions and open voicing', () => {
    const inv1 = generateChordNotes({ rootMidi: 60, scale: 'Major', degree: 1, quality: 'Major', voicing: 'Inversion1', inversion: 0 });
    expect(inv1).toEqual([64, 67, 72]); // E4, G4, C5

    const open = generateChordNotes({ rootMidi: 60, scale: 'Major', degree: 1, quality: 'Major', voicing: 'Open', inversion: 0 });
    expect(open).toEqual([60, 67, 76]); // E4 raised an octave -> E5 (76)
  });

  it('resolves diatonic qualities per scale degree', () => {
    expect(qualityForDegree('Major', 1)).toBe('Maj7');
    expect(qualityForDegree('Major', 2)).toBe('Min7');
    expect(qualityForDegree('Major', 5)).toBe('Dom7');
    expect(qualityForDegree('HarmonicMinor', 5)).toBe('Dom7');
    expect(qualityForDegree('HarmonicMinor', 7)).toBe('Dim7');
  });

  it('strums chord with up/down direction and delay calculation', () => {
    const notes = [60, 64, 67, 71];
    const down = strumChord(notes, { direction: 'Down', spacingMs: 20, humanizeMs: 0, velocitySpread: 0, bpm: 120 }, 100);
    expect(down).toHaveLength(4);
    expect(down[0].note).toBe(60);
    expect(down[0].delayMs).toBe(0);
    expect(down[1].delayMs).toBe(20);
    expect(down[3].delayMs).toBe(60);

    const up = strumChord(notes, { direction: 'Up', spacingMs: 20, humanizeMs: 0, velocitySpread: 0, bpm: 120 }, 100);
    expect(up[0].note).toBe(71);
    expect(up[0].delayMs).toBe(0);
    expect(up[3].note).toBe(60);
    expect(up[3].delayMs).toBe(60);
  });

  it('recognizes chord quality from note collection', () => {
    const resMaj = inferChordQuality([60, 64, 67]);
    expect(resMaj.quality).toBe('Major');

    const resMin7 = inferChordQuality([60, 63, 67, 70]);
    expect(resMin7.quality).toBe('Min7');
  });

  it('stores and initializes 16-pad Chord Memory bank diatonically and via capture', () => {
    const bank = new McxChordMemoryBank('Major', 60);
    const p1 = bank.getSlot(0);
    expect(p1?.label).toContain('C4 Maj7');
    expect(p1?.notes).toEqual([60, 64, 67, 71]);

    const p5 = bank.getSlot(4);
    expect(p5?.label).toContain('G4 Dom7');

    bank.captureNotes(15, [62, 65, 69]); // D minor
    const captured = bank.getSlot(15);
    expect(captured?.label).toContain('D4 Minor*');
    expect(captured?.notes).toEqual([62, 65, 69]);
  });
});
