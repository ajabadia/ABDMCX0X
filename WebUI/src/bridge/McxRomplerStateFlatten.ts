/**
 * ABDMCX0X -- McxRomplerStateFlatten.ts
 * Canonical flat state builders, drum defaults & covers from @abdsynths/shared. Strictly < 80 lines.
 */

import {
  EMAX_FACTORY_PRESETS,
  EMULATOR1_FACTORY_PRESETS,
  EOS_FACTORY_PRESETS,
  TB303_FACTORY_PRESETS,
  buildDefaultRomplerFlatState,
  extractRomplerPatchMeta,
  flattenRomplerStateJson,
  resolveTrDigitalP4Cover,
} from '@abdsynths/shared/components/synth-engines';

export { buildDefaultRomplerFlatState, extractRomplerPatchMeta, flattenRomplerStateJson };

export const DRUM_SLOT_DEFAULTS: Record<string, number> = {
  level: 1, pan: 0, cutoffHz: 14000, resonance: 0.1, decayMs: 280, muteGroup: 0, triggerMode: 0, pitchKeyTrack: 0, reverbSend: 0.25, chorusSend: 0, delaySend: 0,
};

export const ENGINE_DEFAULT_COVERS: Record<string, string> = {
  la50_synth: '/assets/models/roland-d50.webp',
  cm32_synth: '/assets/models/roland-cm32.webp',
  d110_synth: '/assets/models/roland-d110.webp',
  u220_synth: '/assets/models/roland-u220.webp',
  d70_synth: '/assets/models/roland-d70.webp',
  jv880_synth: '/assets/models/roland-jv880.webp',
  tb303_synth: '/assets/models/roland-tb303.webp',
  emax_synth: '/assets/models/emu-emax2.webp',
  eos_synth: '/assets/models/emu-eos.webp',
  emulator1_synth: '/assets/models/emu-emulator1.webp',
  tr808_synth: '/assets/models/roland-tr808.webp',
  tr909_synth: '/assets/models/roland-tr909.webp',
  tr_digital_synth: '/assets/models/roland-tr707.webp',
  minimoog_synth: '/assets/models/minimoog.webp',
  akai_s56_synth: '/assets/models/akai-s5000.webp',
  akai_s950_synth: '/assets/models/akai-s950.webp',
  akai_s3k_synth: '/assets/models/akai-s3000.webp',
  akai_z48_synth: '/assets/models/akai-z48.webp',
  roland_s7xx_synth: '/assets/models/roland-s7xx.webp',
  mikrovius_synth: '/assets/models/mikrovius.webp',
  mc303_synth: '/assets/models/roland-mc303.webp',
  pro800_synth: '/assets/models/abd-pro008.webp',
  sys1m_synth: '/assets/models/roland-system1m.webp',
  matrix6k_synth: '/assets/models/oberheim-matrix6k.webp',
};

export function resolveTrDigitalCover(name?: string, presetIndex?: number): string {
  const p4 = resolveTrDigitalP4Cover(name, presetIndex);
  if (p4) return p4;
  const n = name || '';
  if (presetIndex === 1 || n.includes('727')) return '/assets/models/roland-tr727.webp';
  if (presetIndex === 2 || n.includes('505')) return '/assets/models/roland-tr505.webp';
  if (presetIndex === 3 || n.includes('626')) return '/assets/models/roland-tr626.webp';
  if (presetIndex === 7 || n.includes('Oberheim DX')) return '/assets/models/oberheim-dx.webp';
  if (presetIndex === 8 || n.includes('DR-550')) return '/assets/models/boss-dr550-mkii.webp';
  if (presetIndex === 9 || n.includes('DR-660')) return '/assets/models/boss-dr660.webp';
  return '/assets/models/roland-tr707.webp';
}

function extractNumericMap(obj: Record<string, any> | undefined): Record<string, number> {
  const out: Record<string, number> = {};
  if (!obj) return out;
  for (const [k, v] of Object.entries(obj)) {
    if (typeof v === 'number' && Number.isFinite(v)) out[k] = v;
  }
  return out;
}

export function getEngineFactoryPresetSnapshot(typeId: string, presetIndex: number): Record<string, number> | null {
  if (typeId === 'tb303_synth') {
    const p = TB303_FACTORY_PRESETS[presetIndex] ?? TB303_FACTORY_PRESETS[0];
    return p ? extractNumericMap(p) : null;
  }
  if (typeId === 'emax_synth') {
    const p = EMAX_FACTORY_PRESETS[presetIndex] ?? EMAX_FACTORY_PRESETS[0];
    return p ? extractNumericMap(p) : null;
  }
  if (typeId === 'eos_synth') {
    const p = EOS_FACTORY_PRESETS[presetIndex] ?? EOS_FACTORY_PRESETS[0];
    return p ? extractNumericMap(p) : null;
  }
  if (typeId === 'emulator1_synth') {
    const p = EMULATOR1_FACTORY_PRESETS[presetIndex] ?? EMULATOR1_FACTORY_PRESETS[0];
    return p ? extractNumericMap(p) : null;
  }
  return null;
}

export function buildInitialEngineFlatState(typeId: string, partState: Record<string, any> = {}): Record<string, number> {
  if (typeId === 'tb303_synth' || typeId === 'emax_synth' || typeId === 'eos_synth' || typeId === 'emulator1_synth') {
    return getEngineFactoryPresetSnapshot(typeId, partState.factoryPresetIndex ?? 0) ?? {};
  }
  return buildDefaultRomplerFlatState(partState);
}

export function resolveFallbackParamValue(typeId: string, partState: Record<string, any>, key: string): number {
  if (key.startsWith('drum.')) {
    const [, noteStr, sub] = key.split('.');
    if (sub === 'coarseKey') return Number(noteStr) || 60;
    if (sub && sub in DRUM_SLOT_DEFAULTS) return DRUM_SLOT_DEFAULTS[sub];
  }
  const fb = buildInitialEngineFlatState(typeId, partState)[key];
  return Number.isFinite(fb) ? fb : 0;
}

export function flattenEngineStateJson(engineTypeId: string, stateJson: string): Record<string, number> {
  return flattenRomplerStateJson(stateJson, engineTypeId);
}
