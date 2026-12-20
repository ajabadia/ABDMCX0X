/** ABDMCX0X — SMF Type 0/1 Piano Roll import, multi-track picker, and .abdbank sequence parsing tests. */
import { describe, expect, it, vi } from 'vitest';
import {
  encodeNotesToMidiBytes,
  openMidiTrackPicker,
  parseMidiFileToTracks,
} from '@abdsynths/shared/components';
import { parseAbdbankArchive } from './McxAbdbankParser';

function makeType1TwoTrackMidi(): Uint8Array {
  const t0 = [0x00, 0xff, 0x03, 0x04, 0x42, 0x61, 0x73, 0x73, 0x00, 0x90, 36, 100, 0x60, 0x80, 36, 0x00, 0x00, 0xff, 0x2f, 0x00];
  const t1 = [0x00, 0xff, 0x03, 0x04, 0x4c, 0x65, 0x61, 0x64, 0x00, 0x91, 60, 110, 0x60, 0x81, 60, 0x00, 0x00, 0x91, 64, 110, 0x60, 0x81, 64, 0x00, 0x00, 0xff, 0x2f, 0x00];
  const hdr = [0x4d, 0x54, 0x68, 0x64, 0, 0, 0, 6, 0, 1, 0, 2, 0, 96];
  const trk = (d: number[]) => [0x4d, 0x54, 0x72, 0x6b, 0, 0, 0, d.length, ...d];
  return new Uint8Array([...hdr, ...trk(t0), ...trk(t1)]);
}

function makeStoredZip(files: Array<{ path: string; data: Uint8Array }>): ArrayBuffer {
  const enc = new TextEncoder();
  const parts: Uint8Array[] = [];
  for (const f of files) {
    const name = enc.encode(f.path);
    const h = new Uint8Array(30 + name.length);
    const dv = new DataView(h.buffer);
    dv.setUint32(0, 0x04034b50, true);
    dv.setUint16(26, name.length, true);
    dv.setUint32(18, f.data.length, true);
    dv.setUint32(22, f.data.length, true);
    h.set(name, 30);
    parts.push(h, f.data);
  }
  const total = parts.reduce((s, p) => s + p.length, 0);
  const out = new Uint8Array(total);
  let off = 0;
  for (const p of parts) { out.set(p, off); off += p.length; }
  return out.buffer;
}

describe('SMF MIDI import & .abdbank sequences', () => {
  it('round-trips single-track SMF Type 0 via encodeNotesToMidiBytes -> parseMidiFileToTracks', () => {
    const bytes = encodeNotesToMidiBytes(
      [{ midiNote: 48, startTick: 0, durationTicks: 96, velocity: 100 }, { midiNote: 55, startTick: 96, durationTicks: 48, velocity: 90 }],
      'E1 Riff', 124, 96,
    );
    const parsed = parseMidiFileToTracks(bytes);
    expect(parsed.bpm).toBe(124);
    expect(parsed.tracks).toHaveLength(1);
    expect(parsed.tracks[0].notes).toHaveLength(2);
    expect(parsed.tracks[0].notes[1]).toMatchObject({ midiNote: 55, startTick: 96, durationTicks: 48 });
  });

  it('splits Type 1 multi-track MIDI and opens track picker when >1 track', () => {
    const parsed = parseMidiFileToTracks(makeType1TwoTrackMidi());
    expect(parsed.tracks).toHaveLength(2);
    expect(parsed.tracks[0].label).toContain('Bass');
    expect(parsed.tracks[1].label).toContain('Lead');

    const host = document.createElement('div');
    const onChoose = vi.fn();
    openMidiTrackPicker(host, parsed, 'es', onChoose);
    expect(onChoose).not.toHaveBeenCalled();
    const sel = host.querySelector('select') as HTMLSelectElement;
    expect(sel.options.length).toBe(3); // 2 tracks + merge
    sel.value = '1';
    (host.querySelector('button.is-active') as HTMLButtonElement).click();
    expect(onChoose).toHaveBeenCalledTimes(1);
    expect(onChoose.mock.calls[0][0].notes).toHaveLength(2);
  });

  it('extracts manifest.sequences and embedded sequences/*.mid from .abdbank', () => {
    const midi = encodeNotesToMidiBytes([{ midiNote: 60, startTick: 0, durationTicks: 96, velocity: 100 }], 'Bin 1', 120, 96);
    const manifest = new TextEncoder().encode(JSON.stringify({
      bankName: 'E1 Demo',
      tones: [{ id: 't1', name: 'Demo Tone' }],
      sequences: [{ id: 'seq_bin1', name: 'E1 Demo (Seq #1)', bpm: 120, ppq: 96, bars: 1, partKind: 'chromatic', notes: [], midiPath: 'sequences/seq_bin1.mid' }],
    }));
    const zip = makeStoredZip([
      { path: 'manifest.json', data: manifest },
      { path: 'sequences/seq_bin1.mid', data: midi },
    ]);
    const parsed = parseAbdbankArchive(zip, 'e1_demo.abdbank', 0);
    expect(parsed.sequences).toHaveLength(1);
    expect(parsed.sequences?.[0].name).toBe('E1 Demo (Seq #1)');
    expect(parsed.sequences?.[0].midiBytes?.slice(0, 4)).toEqual(new Uint8Array([0x4d, 0x54, 0x68, 0x64]));
  });
});
