import { describe, it, expect, vi } from 'vitest';
import { bytesToHex } from '@abdsynths/shared/components/synth-engines';
import { createDefaultPartState } from '../ui/McxPartState';
import { hydratePartArpAndChordFromPreset } from './McxPresetPerfHydrator';

function makeSyxArpJson(opts: { enabled?: boolean; mode?: number; clockDiv?: number; octaves?: number; gateByte?: number; swing?: number; hold?: boolean }) {
  const raw = new Uint8Array(242);
  raw[155] = opts.enabled ? 1 : 0;
  raw[156] = opts.mode ?? 2;
  raw[158] = opts.clockDiv ?? 9; // 1/16
  raw[160] = opts.gateByte ?? 204;
  raw[161] = opts.hold ? 1 : 0;
  raw[163] = opts.swing ?? 10; // 60%
  raw[164] = (opts.octaves ?? 2) - 1;
  return JSON.stringify({ typeId: 'abyssmind_synth', presetName: 'Arp Preset', dm12SyxHex: bytesToHex(raw) });
}

function makeHarness(lockPartPerf = false) {
  const ps = createDefaultPartState(0);
  ps.lockPartPerf = lockPartPerf;
  const hostBridge = { setParam: vi.fn() };
  const updatePartState = vi.fn();
  const chordModal = { getPolyRouter: () => ({ updatePartState }), isOpen: () => false, open: vi.fn() };
  const appState: any = {
    partsState: [ps],
    refs: { chordModal, toneDrawer: { syncPart: vi.fn() } },
    syncArpModalForPart: vi.fn(),
    setLcdLine2: vi.fn(),
  };
  return { ps, hostBridge, updatePartState, appState };
}

describe('McxPresetPerfHydrator (T5.6)', () => {
  it('hydrates per-part Arpeggiator settings from DeepMind SysEx dm12SyxHex', () => {
    const { ps, hostBridge, appState } = makeHarness(false);
    const json = makeSyxArpJson({ enabled: true, mode: 2, clockDiv: 6, octaves: 3, swing: 12, hold: true });

    const res = hydratePartArpAndChordFromPreset(0, json, hostBridge as any, appState);
    expect(res).toEqual({ applied: true, arpApplied: true, chordApplied: false });
    expect(ps.arpEnabled).toBe(true);
    expect(ps.arpMotif).toBe(2);
    expect(ps.arpRate).toBe('1/8');
    expect(ps.arpOctaves).toBe(3);
    expect(ps.arpLatch).toBe(1);
    expect(ps.patternSwing).toBeCloseTo(0.62, 2);
    expect(hostBridge.setParam).toHaveBeenCalledWith(0, 'arpEnabled', 1);
    expect(hostBridge.setParam).toHaveBeenCalledWith(0, 'arpRate', 5);
    expect(appState.syncArpModalForPart).toHaveBeenCalledWith(0);
  });

  it('hydrates Chord & PolyChord state from JSON presets and respects Lock Part Perf guard', () => {
    const { updatePartState, hostBridge, appState } = makeHarness(false);
    const json = JSON.stringify({
      params: { arp_enable: 0, chord_enable: 1, poly_chord_enable: 1, chord_type: 3 },
    });
    const res = hydratePartArpAndChordFromPreset(0, json, hostBridge as any, appState);
    expect(res).toEqual({ applied: true, arpApplied: true, chordApplied: true });
    expect(updatePartState).toHaveBeenCalledWith(0, { chordEnabled: true, polyEnabled: true, chordType: 3 });

    const locked = makeHarness(true);
    const skipped = hydratePartArpAndChordFromPreset(0, json, locked.hostBridge as any, locked.appState);
    expect(skipped).toEqual({ applied: false, reason: 'locked', arpApplied: false, chordApplied: false });
    expect(locked.hostBridge.setParam).not.toHaveBeenCalled();
    expect(locked.updatePartState).not.toHaveBeenCalled();
  });
});
