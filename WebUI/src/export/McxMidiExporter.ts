/**
 * ABDMCX0X -- McxMidiExporter.ts
 * Thin adapter over @abdsynths/shared/utils encodeMidiFileType1 (SMF Type 1).
 * Project-specific song/pattern unroll wrappers kept local. < 200 lines.
 */

import type { McxSongScenesStateDto } from '../bridge/McxSongBridge';
import { ensureMuteMask64, isPartMutedInMask64 } from '../ui/McxSongDrawerViews';
import type { McxPartUiState } from '../ui/McxMixerConsole';
import { encodeMidiFileType1 } from '@abdsynths/shared/utils';

export { encodeMidiFileType1 };

export interface MidiTrackInput {
  name: string;
  channel1to16: number;
  notes: Array<{ midiNote: number; startTick: number; durationTicks: number; velocity: number }>;
}

export function exportPatternSequenceToMidi(partIdx: number, name: string, ch: number, seq: any, bpm = 120): Uint8Array {
  return encodeMidiFileType1({
    ppq: seq?.ppq || 96,
    bpm,
    tracks: [{ name: `P${String(partIdx + 1).padStart(2, '0')} ${name || 'Part'}`, channel1to16: ch || 1, notes: seq?.notes || [] }],
  });
}

export function exportProjectToMidi(
  parts: McxPartUiState[],
  songState: McxSongScenesStateDto | null,
  bpm: number,
  scope: 'pattern' | 'song',
  focusedPart?: number,
): Uint8Array {
  const ppq = 96;
  const ticksPerBar = ppq * 4;
  if (scope === 'pattern' || !songState || !songState.blocks.length) {
    const tracks: MidiTrackInput[] = [];
    parts.forEach((ps, idx) => {
      if (focusedPart !== undefined && idx !== focusedPart) return;
      if (ps.enabled === false || !ps.sequence?.notes?.length) return;
      tracks.push({ name: `P${String(idx + 1).padStart(2, '0')} ${ps.name || 'Part'}`, channel1to16: ps.midiChannel || 1, notes: ps.sequence.notes });
    });
    return encodeMidiFileType1({ ppq, bpm, tracks });
  }

  const tracksByPart = new Map<number, MidiTrackInput>();
  let barCursor = 0;
  for (const blk of songState.blocks) {
    const scene = songState.scenes[blk.sceneIndex];
    const m64 = scene ? ensureMuteMask64({ ...scene }) : [0, 0, 0, 0];
    const blkTranspose = Number(blk.transposeOffset || 0) + Number(scene?.transpose || 0);
    const blkBars = Math.max(1, Number(blk.bars || 4));
    for (let b = 0; b < blkBars; b++) {
      const barStart = (barCursor + b) * ticksPerBar;
      parts.forEach((ps, idx) => {
        if (ps.enabled === false || isPartMutedInMask64(m64, idx)) return;
        const notes = ps.sequence?.notes || [];
        if (!notes.length) return;
        const patTicks = Math.max(ticksPerBar, (ps.sequence?.bars || 1) * ticksPerBar);
        const trSemi = (ps.kind === 'chromatic' && ps.followTranspose !== false) ? blkTranspose : 0;
        let entry = tracksByPart.get(idx);
        if (!entry) {
          entry = { name: `P${String(idx + 1).padStart(2, '0')} ${ps.name || 'Part'}`, channel1to16: ps.midiChannel || 1, notes: [] };
          tracksByPart.set(idx, entry);
        }
        const sliceStart = (b * ticksPerBar) % patTicks;
        for (const n of notes) {
          if (n.startTick >= sliceStart && n.startTick < sliceStart + ticksPerBar) {
            entry.notes.push({
              midiNote: Math.max(0, Math.min(127, n.midiNote + trSemi)),
              startTick: barStart + (n.startTick - sliceStart),
              durationTicks: n.durationTicks,
              velocity: n.velocity,
            });
          }
        }
      });
    }
    barCursor += blkBars;
  }
  return encodeMidiFileType1({ ppq, bpm, tracks: Array.from(tracksByPart.values()) });
}

export function makeMidiDataUrl(bytes: Uint8Array): string {
  let bin = '';
  for (let i = 0; i < bytes.length; i += 0x8000) {
    bin += String.fromCharCode(...bytes.subarray(i, i + 0x8000));
  }
  return `data:audio/midi;base64,${btoa(bin)}`;
}
