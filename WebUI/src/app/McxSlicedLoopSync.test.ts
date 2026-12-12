import { describe, expect, it, vi } from 'vitest';
import { parseAbdbankArchive } from './McxAbdbankParser';
import { McxAppState } from './McxAppState';
import { syncPartFromRomplerEngineState } from './McxSlicedLoopSync';

function buildTestZip(manifestObj: unknown): ArrayBuffer {
  const json = new TextEncoder().encode(JSON.stringify(manifestObj));
  const name = new TextEncoder().encode('manifest.json');
  const buf = new ArrayBuffer(30 + name.length + json.length);
  const v = new DataView(buf);
  const u8 = new Uint8Array(buf);
  v.setUint32(0, 0x04034b50, true);
  v.setUint16(4, 20, true);
  v.setUint32(18, json.length, true);
  v.setUint32(22, json.length, true);
  v.setUint16(26, name.length, true);
  u8.set(name, 30);
  u8.set(json, 30 + name.length);
  return buf;
}

function makeFakeBridge() {
  return {
    isNative: false,
    setSequencerBars: vi.fn(),
    setPartPattern: vi.fn(),
    loadLocalSettingsFallback: () => ({ standaloneBpm: 120, masterTuneHz: 440, maxPolyphony: 64 }),
  } as any;
}

describe('McxSlicedLoopSync & REX2 .abdbank support', () => {
  it('extracts sliceMap and defaultSequence from .abdbank manifest drumKits', () => {
    const zip = buildTestZip({
      schemaVersion: '1.0.0',
      formatId: 'abd_structured_rompler',
      bankId: 'break_138',
      bankName: 'Break 138',
      wavePool: [{ id: 'w_0000', name: 'Kick_01', playMode: 'oneshot', rootKey: 36 }],
      tones: [],
      drumKits: [{
        id: 'kit_001',
        name: 'Break 138',
        slots: [
          { midiNote: 36, name: 'Slice 01', waveId: 'w_0000', muteGroup: 1 },
          { midiNote: 37, name: 'Slice 02', waveId: 'w_0001', muteGroup: 1 },
        ],
        defaultSequence: {
          bars: 1,
          ppq: 96,
          sourceBpm: 138,
          mode: 'drum',
          notes: [{ midiNote: 36, startTick: 0, durationTicks: 48, velocity: 110 }],
        },
      }],
    });

    const parsed = parseAbdbankArchive(zip, 'Break_138.abdbank', 0);
    const kitItem = parsed.items.find((it) => it.bankSlotKind === 'drum_kit');
    expect(kitItem).toBeDefined();
    expect(kitItem?.sliceMap).toEqual({ 36: 'Slice 01', 37: 'Slice 02' });
    expect(kitItem?.defaultSequence?.sourceBpm).toBe(138);
    expect(kitItem?.defaultSequence?.notes).toHaveLength(1);
  });

  it('syncs sliceMap, drumKitPads, wavePeaks, auto-loads defaultSequence once, and clears peaks on VA engines', () => {
    const bridge = makeFakeBridge();
    const state = new McxAppState(bridge);
    const pr = {
      setDrumMap: vi.fn(),
      setPlayableRange: vi.fn(),
      setWavePeaks: vi.fn(),
      loadSequence: vi.fn(),
    };
    const padModal = { isOpen: () => true, syncPart: vi.fn() };
    state.refs.pianoRollModal = pr as any;
    state.refs.padModal = padModal as any;

    const ps = state.partsState[0];
    ps.kind = 'drum_map';
    ps.pendingAutoLoadDefaultSeq = true;

    const romplerDto: any = {
      part: 0,
      engineTypeId: 'structured_rompler',
      state: {
        engineTypeId: 'structured_rompler',
        patch: { partials: [{ enabled: true, wavePeaks: [12, 44, 88] }] },
        drumKit: {
          defaultSequence: {
            bars: 1,
            ppq: 96,
            sourceBpm: 132,
            mode: 'drum',
            notes: [
              { midiNote: 36, startTick: 0, durationTicks: 48, velocity: 110 },
              { midiNote: 37, startTick: 48, durationTicks: 48, velocity: 110 },
            ],
          },
          slots: [
            { midiNote: 36, muteGroup: 1, slotName: 'Break S01', wavePeaks: [15, 95, 40] },
            { midiNote: 37, muteGroup: 1, slotName: 'Break S02', wavePeaks: [10, 60, 20] },
          ],
        },
      },
    };

    syncPartFromRomplerEngineState(0, romplerDto, state, bridge);
    expect(ps.sliceMap).toEqual({ 36: 'Break S01', 37: 'Break S02' });
    expect(ps.drumKitPads).toEqual([
      { note: 36, name: 'Break S01', choke: 1 },
      { note: 37, name: 'Break S02', choke: 1 },
    ]);
    expect(ps.wavePeaksByNote).toEqual({ 36: [15, 95, 40], 37: [10, 60, 20] });
    expect(ps.primaryWavePeaks).toEqual([12, 44, 88]);
    expect(ps.pendingAutoLoadDefaultSeq).toBe(false);
    expect(bridge.setPartPattern).toHaveBeenCalledTimes(1);
    expect(pr.loadSequence).toHaveBeenCalledTimes(1);
    expect(pr.setWavePeaks).toHaveBeenCalledWith({ byNote: { 36: [15, 95, 40], 37: [10, 60, 20] }, fallback: [12, 44, 88] });
    expect(padModal.syncPart).toHaveBeenCalledWith(0, ps);

    // User edits pattern; subsequent state sync must NOT overwrite edited sequence
    ps.sequence = { bars: 2, ppq: 96, mode: 'drum', notes: [{ midiNote: 36, startTick: 0, durationTicks: 24, velocity: 127 }], motion: {} };
    syncPartFromRomplerEngineState(0, romplerDto, state, bridge);
    expect(ps.sequence.bars).toBe(2);
    expect(bridge.setPartPattern).toHaveBeenCalledTimes(1);

    // Switching to non-PCM synth clears wavePeaks cleanly
    syncPartFromRomplerEngineState(0, { part: 0, engineTypeId: 'tb303_synth', state: {} } as any, state, bridge);
    expect(ps.wavePeaksByNote).toBeUndefined();
    expect(ps.primaryWavePeaks).toBeUndefined();
    expect(pr.setWavePeaks).toHaveBeenLastCalledWith({ byNote: {}, fallback: null });
  });
});
