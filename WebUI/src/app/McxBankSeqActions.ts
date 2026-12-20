/** ABDMCX0X — Helpers for loading .abdbank/.mid sequences into the Piano Roll and saving .mid files. */
import { encodeNotesToMidiBytes, openMidiTrackPicker, parseMidiFileToTracks } from '@abdsynths/shared/components';
import { saveOrDownloadExportFile } from '../export/McxWavExporter';
import type { McxHostBridge } from '../bridge/McxHostBridge';
import type { McxAppState } from './McxAppState';
import type { McxBankSequenceEntry } from './McxAbdbankParser';
import { applySequencePayload } from './McxSequenceLibraryWiring';

export function loadMidiBytesIntoPart(
  bytes: Uint8Array,
  name: string,
  partIdx: number,
  state: McxAppState,
  bridge: McxHostBridge,
  fallbackBpm = 120,
): void {
  const modal: any = state.refs.pianoRollModal;
  const parsed = parseMidiFileToTracks(bytes);
  if (parsed.tracks.length === 0) return;
  modal?.open?.(partIdx);
  const hostEl = modal?.el?.querySelector?.('.abd-pianoroll-mode-bar') ?? modal?.el ?? null;
  openMidiTrackPicker(hostEl, parsed, state.globalSettings?.locale, (track) => {
    applySequencePayload({
      formatId: 'abdseq', version: 1,
      name: String(name || track.label || 'MIDI').slice(0, 64),
      bpm: parsed.bpm || fallbackBpm,
      partKind: state.partsState[partIdx]?.kind === 'drum_map' ? 'drum' : 'chromatic',
      bars: track.bars, ppq: 96, notes: track.notes,
    }, partIdx, state, bridge, modal);
  });
}

export function loadBankSequenceIntoPart(
  seq: McxBankSequenceEntry,
  partIdx: number,
  state: McxAppState,
  bridge: McxHostBridge,
): void {
  if (seq.midiBytes && seq.midiBytes.length > 0) {
    loadMidiBytesIntoPart(seq.midiBytes, seq.name, partIdx, state, bridge, seq.bpm);
    return;
  }
  const modal: any = state.refs.pianoRollModal;
  modal?.open?.(partIdx);
  applySequencePayload({
    formatId: 'abdseq', version: 1, name: String(seq.name || 'Bank Seq').slice(0, 64),
    bpm: seq.bpm || 120, partKind: seq.partKind || 'chromatic',
    bars: seq.bars || 1, ppq: seq.ppq === 480 ? 480 : 96, notes: seq.notes || [],
  }, partIdx, state, bridge, modal);
}

export function saveBankSequenceToDisk(seq: McxBankSequenceEntry, bridge: McxHostBridge): void {
  const bytes = (seq.midiBytes && seq.midiBytes.length > 0)
    ? seq.midiBytes
    : encodeNotesToMidiBytes(seq.notes || [], seq.name || 'Sequence', seq.bpm || 120, seq.ppq || 96);
  const stem = String(seq.name || seq.id || 'sequence').replace(/[^a-zA-Z0-9_-]+/g, '_').slice(0, 48) || 'sequence';
  saveOrDownloadExportFile(bridge, bytes, 'midi', 'mid', `${stem}.mid`);
}
