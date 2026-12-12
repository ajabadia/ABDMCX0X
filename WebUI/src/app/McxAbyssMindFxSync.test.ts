import { describe, it, expect, vi } from 'vitest';
import { bytesToHex, decodeDeepMindFxRaw242 } from '@abdsynths/shared/components/synthEngines/index.js';
import { ABYSSMIND_FX_BASE_BAY, syncAbyssMindPresetFxToRack } from './McxAbyssMindFxSync';
import { createDefaultPartState } from '../ui/McxPartState';

function makeSysexStateJson(fxSpecs: Array<{ fxId: number; p1?: number; gain?: number }>, mode = 0) {
  const raw = new Uint8Array(242);
  raw[165] = 0;
  raw[222] = mode;
  fxSpecs.slice(0, 4).forEach((s, i) => {
    const base = 166 + i * 13;
    raw[base] = s.fxId;
    raw[base + 1] = s.p1 ?? 128;
    raw[base + 2] = 96;
    raw[218 + i] = s.gain ?? 120;
  });
  return JSON.stringify({ typeId: 'abyssmind_synth', presetName: 'FX Test', dm12SyxHex: bytesToHex(raw) });
}

function makeHarness(locked = false) {
  const ps = createDefaultPartState(0);
  ps.lockPartFx = locked;
  const rackColumn = {
    mountSlotEffect: vi.fn(),
    updateSlotState: vi.fn(),
  };
  const hostBridge = {
    setRackSlotEngine: vi.fn(),
    setRackSlotBypass: vi.fn(),
    setRackSlotParams: vi.fn(),
    setSlotChainTarget: vi.fn(),
    removeRackSlot: vi.fn(),
    setPartInsertSlot: vi.fn(),
  };
  const appState: any = {
    partsState: [ps],
    refs: { rackColumn, toneDrawer: { updateInsertOptions: vi.fn() } },
    setLcdLine2: vi.fn(),
  };
  return { ps, rackColumn, hostBridge, appState };
}

describe('McxAbyssMindFxSync (T5.6b)', () => {
  it('mounts 4-slot DeepMind SysEx FX into rack bays 4..7 and chains 4->5->6->7->-1 without touching bays 0..3', () => {
    expect(ABYSSMIND_FX_BASE_BAY).toBe(4);
    const { ps, rackColumn, hostBridge, appState } = makeHarness(false);
    const stateJson = makeSysexStateJson([
      { fxId: 1, p1: 180, gain: 120 },
      { fxId: 10, p1: 90, gain: 90 },
      { fxId: 13, p1: 110, gain: 75 },
      { fxId: 9, p1: 64, gain: 105 },
    ]);

    const res = syncAbyssMindPresetFxToRack(0, stateJson, hostBridge as any, appState);
    expect(res).toMatchObject({ applied: true, activeCount: 4, baseBay: 4 });
    expect(ps.insertSlot).toBe(4);
    expect(hostBridge.setPartInsertSlot).toHaveBeenCalledWith(0, 4);
    expect(rackColumn.mountSlotEffect.mock.calls.map((c: any[]) => c[0])).toEqual([4, 5, 6, 7]);
    expect(hostBridge.setSlotChainTarget.mock.calls).toEqual([[4, 5], [5, 6], [6, 7], [7, -1]]);
    expect(decodeDeepMindFxRaw242(new Uint8Array(242)).slots[0].bypass).toBe(true);
  });

  it('clears previous AbyssMind insert bays 4..7 on bypass presets while preserving bays 0..3', () => {
    const { ps, rackColumn, hostBridge, appState } = makeHarness(false);
    ps.insertSlot = 4;
    const bypassJson = makeSysexStateJson([{ fxId: 1 }], 2);

    const res = syncAbyssMindPresetFxToRack(0, bypassJson, hostBridge as any, appState);
    expect(res).toMatchObject({ applied: true, activeCount: 0 });
    expect(ps.insertSlot).toBe(-1);
    expect(hostBridge.setPartInsertSlot).toHaveBeenCalledWith(0, -1);
    expect(rackColumn.mountSlotEffect.mock.calls.map((c: any[]) => c[0])).toEqual([4, 5, 6, 7]);
  });

  it('skips Rack mutations completely when Lock Part FX is enabled', () => {
    const { ps, rackColumn, hostBridge, appState } = makeHarness(true);
    ps.insertSlot = 5;
    const stateJson = makeSysexStateJson([{ fxId: 1 }, { fxId: 13 }], 0);

    const res = syncAbyssMindPresetFxToRack(0, stateJson, hostBridge as any, appState);
    expect(res).toEqual({ applied: false, reason: 'locked', activeCount: 0 });
    expect(ps.insertSlot).toBe(5);
    expect(rackColumn.mountSlotEffect).not.toHaveBeenCalled();
    expect(hostBridge.setPartInsertSlot).not.toHaveBeenCalled();
  });
});
