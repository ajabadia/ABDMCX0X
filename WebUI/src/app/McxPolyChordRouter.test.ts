import { describe, expect, it } from 'vitest';
import { McxPolyChordRouter } from './McxPolyChordRouter';

describe('McxPolyChordRouter', () => {
  it('passes through single notes when disabled and expands transposed Chord Memory when enabled', () => {
    const router = new McxPolyChordRouter();
    expect(router.expandNoteOn(0, 60)).toEqual([60]);

    router.updatePartState(0, { chordEnabled: true, chordType: 1 });
    expect(router.expandNoteOn(0, 62)).toEqual([62, 66, 69]);
    expect(router.expandNoteOff(0, 62)).toEqual([62, 66, 69]);
  });

  it('routes independent per-key chords in PolyChord mode and isolates parts', () => {
    const router = new McxPolyChordRouter();
    router.updatePartState(0, { polyEnabled: true });
    router.setPolyKey(0, 0, { root: 0, type: 3 }); // C -> C Maj7 [0,4,7,11]
    router.setPolyKey(0, 2, { root: 2, type: 2 }); // D -> D Min [0,3,7]

    expect(router.expandNoteOn(0, 60)).toEqual([60, 64, 67, 71]);
    expect(router.expandNoteOn(0, 62)).toEqual([62, 65, 69]);
    expect(router.expandNoteOn(1, 60)).toEqual([60]);
  });

  it('releases exact held notes on noteOff even if PolyChord is toggled off mid-note', () => {
    const router = new McxPolyChordRouter();
    router.updatePartState(2, { polyEnabled: true });
    router.setPolyKey(2, 0, { root: 0, type: 1 }); // C Maj

    expect(router.expandNoteOn(2, 60)).toEqual([60, 64, 67]);
    router.updatePartState(2, { polyEnabled: false });
    expect(router.expandNoteOff(2, 60)).toEqual([60, 64, 67]);
    expect(router.expandNoteOn(2, 60)).toEqual([60]);
  });
});
