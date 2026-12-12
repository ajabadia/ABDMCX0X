/**
 * ABDMCX0X — McxSlicedLoopSync.ts
 * Syncs StructuredRompler / REX2 sliced loop defaultSequence, sliceMap, pad list, and PCM wavePeaks.
 * Strictly < 200 lines.
 */

import { DEFAULT_DRUM_MAP } from './McxPianoRollSync';
import type { McxHostBridge, McxPartEngineStateDto } from '../bridge/McxHostBridge';
import type { McxPartUiState } from '../ui/McxPartState';
import type { McxAppState } from './McxAppState';

type DefaultSeq = NonNullable<McxPartUiState['defaultSequence']>;

function normalizeSequence(raw: any): DefaultSeq | undefined {
  if (!raw || !Array.isArray(raw.notes) || raw.notes.length === 0) return undefined;
  const bars = Math.max(1, Math.min(32, Math.round(Number(raw.bars) || 1)));
  const ppq = Number(raw.ppq) === 480 ? 480 : 96;
  const bpm = Number(raw.sourceBpm);
  const notes = raw.notes
    .filter((n: any) => n && Number.isFinite(Number(n.midiNote)))
    .map((n: any) => ({
      midiNote: Math.max(0, Math.min(127, Math.round(Number(n.midiNote)))),
      startTick: Math.max(0, Math.round(Number(n.startTick) || 0)),
      durationTicks: Math.max(1, Math.round(Number(n.durationTicks) || 24)),
      velocity: Math.max(1, Math.min(127, Math.round(Number(n.velocity) || 100))),
    }));
  if (notes.length === 0) return undefined;
  return {
    bars, ppq,
    ...(Number.isFinite(bpm) && bpm >= 20 && bpm <= 300 ? { sourceBpm: bpm } : {}),
    mode: raw.mode === 'chromatic' ? 'chromatic' : 'drum',
    notes,
  };
}

export function preparePartBankLoad(
  partIdx: number,
  item: { sliceMap?: Record<number, string>; defaultSequence?: DefaultSeq },
  isDrum: boolean,
  state?: McxAppState
): void {
  const ps = state?.partsState[partIdx];
  if (!ps) return;
  ps.sliceMap = isDrum ? item.sliceMap : undefined;
  ps.drumKitPads = undefined;
  ps.defaultSequence = isDrum ? item.defaultSequence : undefined;
  ps.pendingAutoLoadDefaultSeq = isDrum;
}

export function applyDefaultSequenceToPart(
  partIdx: number,
  defaultSeq: DefaultSeq,
  state: McxAppState,
  bridge: McxHostBridge
): void {
  const norm = normalizeSequence(defaultSeq);
  if (!norm) return;
  const seq = { bars: norm.bars, ppq: norm.ppq, mode: norm.mode || 'drum', notes: norm.notes, motion: {} };
  const ps = state.partsState[partIdx];
  if (ps) {
    ps.defaultSequence = norm;
    ps.sequence = seq;
  }
  bridge.setSequencerBars?.(seq.bars);
  bridge.setPartPattern?.(partIdx, seq);
  state.refs.stepStrip?.syncFromSequence(partIdx, seq);
  if (partIdx === state.focusedPart) {
    state.refs.pianoRollModal?.loadSequence?.(seq);
  }
  const bpmTag = norm.sourceBpm ? ` @ ${norm.sourceBpm} BPM` : '';
  state.setLcdLine2?.(`P${String(partIdx + 1).padStart(2, '0')} SLICED LOOP: ${seq.notes.length} SLICES${bpmTag}`);
}

function toPeaks(raw: unknown): number[] | undefined {
  if (!Array.isArray(raw) || raw.length === 0) return undefined;
  const nums = raw.map((v) => Math.max(0, Math.min(100, Math.round(Number(v) || 0))));
  return nums.length > 0 ? nums : undefined;
}

export function syncPartFromRomplerEngineState(
  partIdx: number,
  dto: McxPartEngineStateDto,
  state: McxAppState,
  bridge: McxHostBridge
): void {
  const ps = state.partsState[partIdx];
  if (!ps) return;
  let parsed: any = dto?.stateJson ?? (dto as { state?: unknown })?.state;
  if (typeof parsed === 'string') {
    try { parsed = JSON.parse(parsed); } catch { parsed = null; }
  }
  const engineId = String(dto?.engineTypeId || parsed?.engineTypeId || ps.engineTypeId || '');
  const isRompler = engineId === 'structured_rompler' || engineId === 'jv880_synth'
    || Boolean(parsed?.patch?.partials) || Boolean(parsed?.drumKit);

  if (!isRompler || !parsed) {
    ps.wavePeaksByNote = undefined;
    ps.primaryWavePeaks = undefined;
    ps.pendingAutoLoadDefaultSeq = false;
  } else {
    let primary: number[] | undefined;
    const partials = Array.isArray(parsed.patch?.partials) ? parsed.patch.partials : [];
    for (const pt of partials) {
      if (pt?.enabled === false) continue;
      const pk = toPeaks(pt?.wavePeaks);
      if (pk) { primary = pk; break; }
    }
    ps.primaryWavePeaks = primary;

    const peaksByNote: Record<number, number[]> = {};
    const sliceMap: Record<number, string> = {};
    const pads: Array<{ note: number; name: string; choke?: number }> = [];
    const slots = Array.isArray(parsed.drumKit?.slots) ? parsed.drumKit.slots : [];
    for (const sl of slots) {
      const note = Number(sl?.midiNote);
      if (!Number.isFinite(note) || note < 0 || note > 127) continue;
      const pk = toPeaks(sl?.wavePeaks);
      if (pk) peaksByNote[note] = pk;
      const label = String(sl?.slotName || sl?.waveName || '').trim();
      if (label) sliceMap[note] = label;
      if (label || pk) {
        const mg = Number(sl?.muteGroup) || 0;
        pads.push({ note, name: label || `Slice ${note}`, ...(mg > 0 ? { choke: mg } : {}) });
      }
    }
    pads.sort((a, b) => a.note - b.note);
    ps.wavePeaksByNote = Object.keys(peaksByNote).length > 0 ? peaksByNote : undefined;
    if (pads.length > 0) {
      ps.drumKitPads = pads;
      if (Object.keys(sliceMap).length > 0) ps.sliceMap = sliceMap;
    }

    const seq = normalizeSequence(parsed.drumKit?.defaultSequence);
    if (seq) {
      ps.defaultSequence = seq;
      if (ps.pendingAutoLoadDefaultSeq) {
        ps.pendingAutoLoadDefaultSeq = false;
        applyDefaultSequenceToPart(partIdx, seq, state, bridge);
      }
    } else if (ps.pendingAutoLoadDefaultSeq) {
      ps.pendingAutoLoadDefaultSeq = false;
    }
  }

  if (partIdx === state.focusedPart) {
    const pr = state.refs.pianoRollModal as any;
    if (pr) {
      if (ps.kind === 'drum_map') {
        const dm = ps.sliceMap || DEFAULT_DRUM_MAP || {};
        pr.setDrumMap?.(dm);
        const keys = Object.keys(dm).map(Number);
        if (keys.length > 0) pr.setPlayableRange?.({ min: Math.min(...keys, 35), max: Math.max(...keys, 56) });
      }
      pr.setWavePeaks?.({ byNote: ps.wavePeaksByNote || {}, fallback: ps.primaryWavePeaks || null });
    }
    if (state.refs.padModal?.isOpen?.()) {
      state.refs.padModal.syncPart(partIdx, ps);
    }
  }
}
