/**
 * ABDMCX0X -- McxPresetPerfHydrator.ts
 * Hydrates per-part Arpeggiator & Chord/PolyChord state from loaded presets (SysEx or JSON)
 * with non-destructive Lock Part Perf guard. Strictly < 150 lines. Zero emojis.
 */

import { decodeDeepMindRaw242, hexToBytes242 } from '@abdsynths/shared/components/synth-engines';
import type { McxAppState } from './McxAppState';
import type { McxHostBridge } from '../bridge/McxHostBridge';

const ARP_RATE_TO_IDX: Record<string, number> = {
  '1/32': 1, '1/16T': 2, '1/16': 3, '1/8T': 4, '1/8': 5, '1/4': 7,
};

const DM_DIV_TO_RATE: readonly string[] = [
  '1/4', '1/4', '1/4', '1/4', '1/8', '1/8', '1/8', '1/8T', '1/8T', '1/16', '1/16T', '1/32', '1/32',
];

export interface ParsedPresetPerf {
  arp?: { enabled: boolean; motif: number; rate: string; octaves: number; gate: number; swingPct: number; latch: number };
  chord?: { chordEnabled: boolean; polyEnabled: boolean; chordType?: number };
}

export interface PresetPerfHydrationResult {
  applied: boolean;
  reason?: 'locked' | 'no_perf';
  arpApplied: boolean;
  chordApplied: boolean;
}

export function extractPerfFromStateJson(stateJson: string | Record<string, unknown>): ParsedPresetPerf {
  let obj: any = stateJson;
  if (typeof obj === 'string') {
    const trimmed = obj.trim();
    if (!trimmed) return {};
    try { obj = JSON.parse(trimmed); } catch { return {}; }
  }
  if (!obj || typeof obj !== 'object') return {};

  const hex = obj.dm12SyxHex || obj.syxHex;
  if (typeof hex === 'string' && hex.length >= 484) {
    const raw = hexToBytes242(hex);
    if (raw) {
      const dec = decodeDeepMindRaw242(raw);
      const a = dec.arp;
      return {
        arp: {
          enabled: Boolean(a.enabled),
          motif: Math.min(5, Math.max(0, Number(a.mode) || 0)),
          rate: DM_DIV_TO_RATE[a.clockDiv] || '1/16',
          octaves: Math.min(4, Math.max(1, Number(a.octaves) || 1)),
          gate: Math.min(100, Math.max(10, Number(a.gatePct) || 80)),
          swingPct: Math.min(75, Math.max(50, Number(a.swingPct) || 50)),
          latch: a.hold ? 1 : 0,
        },
      };
    }
  }

  const out: ParsedPresetPerf = {};
  const p = obj.params && typeof obj.params === 'object' ? obj.params : null;
  const srcArp = obj.arp && typeof obj.arp === 'object' ? obj.arp : null;
  if (srcArp || (p && ('arp_enable' in p || 'arp_mode' in p))) {
    const enabled = Boolean(srcArp?.enabled ?? ((p?.arp_enable ?? 0) >= 0.5));
    const motif = Math.max(0, Math.round(Number(srcArp?.motif ?? p?.arp_mode ?? 0)));
    const divIdx = Math.max(0, Math.min(12, Math.round(Number(p?.arp_clock_divider ?? 9))));
    const rate = typeof srcArp?.rate === 'string' && ARP_RATE_TO_IDX[srcArp.rate] ? srcArp.rate : (DM_DIV_TO_RATE[divIdx] || '1/16');
    const oct = Math.min(4, Math.max(1, Math.round(Number(srcArp?.octaves ?? ((p?.arp_octave ?? 0) + 1)))));
    const gate = Math.min(100, Math.max(10, Math.round(Number(srcArp?.gate ?? ((Number(p?.arp_gate_time ?? 204) / 255) * 100)))));
    const swingPct = Math.min(75, Math.max(50, Math.round(Number(srcArp?.swing ?? (50 + Number(p?.arp_swing ?? 0))))));
    const latch = Number(srcArp?.latch ?? ((p?.arp_hold ?? 0) >= 0.5 ? 1 : 0));
    out.arp = { enabled, motif, rate, octaves: oct, gate, swingPct, latch };
  }

  const srcChord = obj.chord && typeof obj.chord === 'object' ? obj.chord : null;
  if (srcChord || (p && ('chord_enable' in p || 'poly_chord_enable' in p))) {
    out.chord = {
      chordEnabled: Boolean(srcChord?.chordEnabled ?? ((p?.chord_enable ?? 0) >= 0.5)),
      polyEnabled: Boolean(srcChord?.polyEnabled ?? ((p?.poly_chord_enable ?? 0) >= 0.5)),
      ...(typeof (srcChord?.chordType ?? p?.chord_type) === 'number'
        ? { chordType: Math.max(0, Math.round(Number(srcChord?.chordType ?? p?.chord_type))) }
        : {}),
    };
  }
  return out;
}

export function hydratePartArpAndChordFromPreset(
  partIndex: number,
  stateJson: string | Record<string, unknown>,
  hostBridge: Partial<McxHostBridge>,
  appState?: McxAppState,
): PresetPerfHydrationResult {
  const tag = `P${String(partIndex + 1).padStart(2, '0')}`;
  const ps = appState?.partsState?.[partIndex];
  if (ps?.lockPartPerf) {
    appState?.setLcdLine2?.(`${tag} ARP/CHORD LOCKED - SKIPPED`);
    return { applied: false, reason: 'locked', arpApplied: false, chordApplied: false };
  }

  const parsed = extractPerfFromStateJson(stateJson);
  let arpApplied = false;
  let chordApplied = false;

  if (parsed.arp && ps) {
    const a = parsed.arp;
    ps.arpEnabled = a.enabled;
    ps.arpMotif = a.motif;
    ps.arpRate = a.rate;
    ps.arpOctaves = a.octaves;
    ps.arpGate = a.gate;
    ps.arpLatch = a.latch;
    ps.patternSwing = a.swingPct / 100;
    hostBridge.setParam?.(partIndex, 'arpEnabled', a.enabled ? 1 : 0);
    hostBridge.setParam?.(partIndex, 'arpMotif', a.motif);
    hostBridge.setParam?.(partIndex, 'arpRate', ARP_RATE_TO_IDX[a.rate] ?? 3);
    hostBridge.setParam?.(partIndex, 'arpOctaves', a.octaves);
    hostBridge.setParam?.(partIndex, 'arpGate', a.gate / 100);
    hostBridge.setParam?.(partIndex, 'arpSwing', ps.patternSwing);
    hostBridge.setParam?.(partIndex, 'arpLatch', a.latch);
    appState?.syncArpModalForPart?.(partIndex);
    appState?.refs?.toneDrawer?.syncPart?.(partIndex, ps);
    arpApplied = true;
  }

  const chordModal = appState?.refs?.chordModal;
  if (parsed.chord && chordModal) {
    chordModal.getPolyRouter().updatePartState(partIndex, parsed.chord);
    if (chordModal.isOpen()) chordModal.open(partIndex);
    chordApplied = true;
  }

  if (!arpApplied && !chordApplied) {
    return { applied: false, reason: 'no_perf', arpApplied: false, chordApplied: false };
  }
  return { applied: true, arpApplied, chordApplied };
}
