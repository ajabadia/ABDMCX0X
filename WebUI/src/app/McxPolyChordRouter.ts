/**
 * ABDMCX0X -- McxPolyChordRouter.ts
 * Per-part PolyChord (12-key independent chords) & Chord Memory router powered by ABDShared CHORD_TYPES.
 * Strictly < 120 lines. 0 #hex/rgb literals. Zero emojis.
 */

import {
  CHORD_TYPES,
  DEFAULT_CHORD_STATE,
  createDefaultPolyMap,
  type ChordModalState,
  type PolyKeyEntry,
} from '@abdsynths/shared/components';

export interface McxPartChordState extends ChordModalState {
  customIntervals: number[];
}

const clampMidi = (n: number): number => Math.max(0, Math.min(127, Math.round(n)));
const dedupeSorted = (notes: number[]): number[] => [...new Set(notes.map(clampMidi))].sort((a, b) => a - b);

function cloneState(src?: Partial<McxPartChordState>): McxPartChordState {
  return {
    ...DEFAULT_CHORD_STATE,
    ...src,
    polyMap: Array.isArray(src?.polyMap)
      ? src.polyMap.map((m) => ({ root: Number(m.root) || 0, type: Number(m.type) || 0 }))
      : createDefaultPolyMap(),
    customIntervals: Array.isArray(src?.customIntervals) ? [...src.customIntervals] : [],
  };
}

function resolveTypeIntervals(typeId: number, customIntervals: number[] = []): number[] {
  if (typeId === 0 && customIntervals.length > 0) return customIntervals;
  const spec = CHORD_TYPES.find((t) => t.id === typeId);
  return spec?.intervals?.length ? spec.intervals : [0, 4, 7];
}

export class McxPolyChordRouter {
  private readonly partStates = new Map<number, McxPartChordState>();
  private readonly activeNotes = new Map<string, number[]>();

  public getPartState(partIdx: number): McxPartChordState {
    const existing = this.partStates.get(partIdx);
    if (existing) return cloneState(existing);
    const created = cloneState();
    this.partStates.set(partIdx, created);
    return cloneState(created);
  }

  public updatePartState(partIdx: number, patch: Partial<McxPartChordState>): void {
    const curr = this.getPartState(partIdx);
    const next = cloneState({
      ...curr,
      ...patch,
      polyMap: Array.isArray(patch.polyMap) ? patch.polyMap : curr.polyMap,
      customIntervals: Array.isArray(patch.customIntervals) ? patch.customIntervals : curr.customIntervals,
    });
    this.partStates.set(partIdx, next);
  }

  public setPolyKey(partIdx: number, keyIdx: number, entry: PolyKeyEntry): void {
    const curr = this.getPartState(partIdx);
    if (keyIdx < 0 || keyIdx >= 12) return;
    curr.polyMap[keyIdx] = {
      root: Math.max(0, Math.min(11, Math.round(Number(entry.root) || 0))),
      type: Math.max(0, Math.round(Number(entry.type) || 0)),
    };
    this.partStates.set(partIdx, curr);
  }

  public resolveNotesForKey(partIdx: number, midiNote: number): number[] {
    const cleanKey = clampMidi(midiNote);
    const st = this.partStates.get(partIdx);
    if (!st) return [cleanKey];

    if (st.polyEnabled) {
      const entry = st.polyMap[cleanKey % 12] || { root: cleanKey % 12, type: 1 };
      const intervals = resolveTypeIntervals(entry.type, st.customIntervals);
      const octaveBase = Math.floor(cleanKey / 12) * 12;
      const rootMidi = octaveBase + entry.root;
      return dedupeSorted(intervals.map((intv) => rootMidi + intv));
    }

    if (st.chordEnabled) {
      const intervals = resolveTypeIntervals(st.chordType, st.customIntervals);
      return dedupeSorted(intervals.map((intv) => cleanKey + intv));
    }

    return [cleanKey];
  }

  public expandNoteOn(partIdx: number, midiNote: number): number[] {
    const cleanKey = clampMidi(midiNote);
    const expanded = this.resolveNotesForKey(partIdx, cleanKey);
    this.activeNotes.set(`${partIdx}:${cleanKey}`, expanded);
    return expanded;
  }

  public expandNoteOff(partIdx: number, midiNote: number): number[] {
    const cleanKey = clampMidi(midiNote);
    const key = `${partIdx}:${cleanKey}`;
    const stored = this.activeNotes.get(key);
    this.activeNotes.delete(key);
    return stored && stored.length > 0 ? stored : [cleanKey];
  }
}
