/**
 * ABDMCX0X -- McxEngineCatalogDefaults.ts
 * Fallback descriptors for multi-engine slots, factory Rompler patches, and mixer route badges.
 * Strict line limit: < 200 lines.
 */

import {
  JV880_FACTORY_NAMES,
  getEngineFactoryPresets,
  getEngineMetadata,
} from '@abdsynths/shared/components/synth-engines';
import type { McxEngineDescriptorDto } from '../bridge/McxHostBridge';
import type { McxPartUiState } from './McxMixerConsole';

export const DEFAULT_ENGINE_CATALOG: McxEngineDescriptorDto[] = [
  { index: 0, typeId: 'structured_rompler', displayName: 'Structured Rompler', supportsDrumMode: true, supportsChromaticMode: true, supportsBankArchives: true, maxRecommendedInstances: 16 },
  { index: 1, typeId: 'external_midi', displayName: 'External MIDI', supportsDrumMode: true, supportsChromaticMode: true, supportsBankArchives: false, maxRecommendedInstances: 16 },
  { index: 10, typeId: 'minimoog_synth', displayName: 'MinMg Model D', supportsDrumMode: false, supportsChromaticMode: true, supportsBankArchives: false, maxRecommendedInstances: 64 },
  { index: 11, typeId: 'pro800_synth', displayName: 'Pro-800 Analog', supportsDrumMode: false, supportsChromaticMode: true, supportsBankArchives: true, maxRecommendedInstances: 64 },
  { index: 12, typeId: 'tb303_synth', displayName: 'Roland TB-303', supportsDrumMode: false, supportsChromaticMode: true, supportsBankArchives: false, maxRecommendedInstances: 16 },
  { index: 13, typeId: 'abyssmind_synth', displayName: 'AbyssMind Poly', supportsDrumMode: false, supportsChromaticMode: true, supportsBankArchives: true, maxRecommendedInstances: 8 },
  { index: 14, typeId: 'mikrovius_synth', displayName: 'MikroVius VA', supportsDrumMode: false, supportsChromaticMode: true, supportsBankArchives: true, maxRecommendedInstances: 64 },
  { index: 15, typeId: 'mcs48_synth', displayName: 'MCS-48 Micro-Synth', supportsDrumMode: false, supportsChromaticMode: true, supportsBankArchives: false, maxRecommendedInstances: 16 },
  { index: 16, typeId: 'sys1m_synth', displayName: 'Roland SYSTEM-1m', supportsDrumMode: false, supportsChromaticMode: true, supportsBankArchives: true, maxRecommendedInstances: 16 },
  { index: 17, typeId: 'sys8_synth', displayName: 'Roland SYSTEM-8', supportsDrumMode: false, supportsChromaticMode: true, supportsBankArchives: true, maxRecommendedInstances: 16 },
  { index: 18, typeId: 'matrix6k_synth', displayName: 'Oberheim Matrix-6000', supportsDrumMode: false, supportsChromaticMode: true, supportsBankArchives: true, maxRecommendedInstances: 16 },
  { index: 20, typeId: 'la50_synth', displayName: 'Roland D-50', supportsDrumMode: false, supportsChromaticMode: true, supportsBankArchives: true, maxRecommendedInstances: 8 },
  { index: 21, typeId: 'd110_synth', displayName: 'Roland D-110', supportsDrumMode: false, supportsChromaticMode: true, supportsBankArchives: true, maxRecommendedInstances: 8 },
  { index: 22, typeId: 'cm32_synth', displayName: 'Roland CM-32L', supportsDrumMode: false, supportsChromaticMode: true, supportsBankArchives: true, maxRecommendedInstances: 8 },
  { index: 23, typeId: 'd70_synth', displayName: 'Roland D-70', supportsDrumMode: true, supportsChromaticMode: true, supportsBankArchives: true, maxRecommendedInstances: 16 },
  { index: 30, typeId: 'u220_synth', displayName: 'Roland U-220', supportsDrumMode: true, supportsChromaticMode: true, supportsBankArchives: true, maxRecommendedInstances: 16 },
  { index: 31, typeId: 'jv880_synth', displayName: 'Roland JV-880', supportsDrumMode: false, supportsChromaticMode: true, supportsBankArchives: true, maxRecommendedInstances: 16 },
  { index: 40, typeId: 'emulator1_synth', displayName: 'E-mu Emulator I', supportsDrumMode: false, supportsChromaticMode: true, supportsBankArchives: true, maxRecommendedInstances: 64 },
  { index: 41, typeId: 'emax_synth', displayName: 'E-mu Emax II', supportsDrumMode: false, supportsChromaticMode: true, supportsBankArchives: true, maxRecommendedInstances: 16 },
  { index: 42, typeId: 'eos_synth', displayName: 'E-mu EOS / E4', supportsDrumMode: false, supportsChromaticMode: true, supportsBankArchives: true, maxRecommendedInstances: 64 },
  { index: 43, typeId: 'akai_s950_synth', displayName: 'Akai S900 / S950', supportsDrumMode: false, supportsChromaticMode: true, supportsBankArchives: true, maxRecommendedInstances: 64 },
  { index: 44, typeId: 'akai_s3k_synth', displayName: 'Akai S3000XL', supportsDrumMode: false, supportsChromaticMode: true, supportsBankArchives: true, maxRecommendedInstances: 64 },
  { index: 45, typeId: 'akai_s56_synth', displayName: 'Akai S5000 / S6000', supportsDrumMode: false, supportsChromaticMode: true, supportsBankArchives: true, maxRecommendedInstances: 64 },
  { index: 46, typeId: 'akai_z48_synth', displayName: 'Akai Z4 / Z8 / MPC4K', supportsDrumMode: false, supportsChromaticMode: true, supportsBankArchives: true, maxRecommendedInstances: 64 },
  { index: 47, typeId: 'roland_s7xx_synth', displayName: 'Roland S-7xx / S-5xx', supportsDrumMode: false, supportsChromaticMode: true, supportsBankArchives: true, maxRecommendedInstances: 64 },
  { index: 50, typeId: 'tr808_synth', displayName: 'Roland TR-808', supportsDrumMode: true, supportsChromaticMode: false, supportsBankArchives: false, maxRecommendedInstances: 16 },
  { index: 51, typeId: 'tr909_synth', displayName: 'Roland TR-909', supportsDrumMode: true, supportsChromaticMode: false, supportsBankArchives: false, maxRecommendedInstances: 16 },
  { index: 52, typeId: 'tr_digital_synth', displayName: 'TR Digital Multi', supportsDrumMode: true, supportsChromaticMode: false, supportsBankArchives: false, maxRecommendedInstances: 16 },
  { index: 53, typeId: 'mc303_synth', displayName: 'Roland MC-303', supportsDrumMode: true, supportsChromaticMode: true, supportsBankArchives: true, maxRecommendedInstances: 16 },
];

export function mergeEngineCatalog(incoming: McxEngineDescriptorDto[]): McxEngineDescriptorDto[] {
  const merged = [...DEFAULT_ENGINE_CATALOG];
  for (const e of incoming) {
    if (!e.typeId) continue;
    const byId = merged.findIndex((m) => m.typeId === e.typeId);
    const idx = byId >= 0 ? byId : merged.findIndex((m) => m.index === e.index);
    if (idx >= 0) merged[idx] = { ...merged[idx], ...e };
    else merged.push(e);
  }
  return merged.sort((a, b) => a.index - b.index);
}

export const DEFAULT_ROMPLER_PRESETS: ReadonlyArray<{ index: number; name: string; isDrum: boolean }> = [
  { index: 0, name: 'TB-303 Acid Bass', isDrum: false },
  { index: 1, name: 'SuperSaw Rave Lead', isDrum: false },
  { index: 2, name: 'Juno Poly Pad', isDrum: false },
  { index: 3, name: 'Reso Sweep Synth', isDrum: false },
  { index: 4, name: 'Pizzicato Pluck', isDrum: false },
  { index: 5, name: 'FM Digital Bell', isDrum: false },
  { index: 6, name: 'Sub Techno Bass', isDrum: false },
  { index: 7, name: 'Noise Sweep FX', isDrum: false },
  { index: 8, name: 'Square Lead 80s', isDrum: false },
  { index: 9, name: 'Eurodance Bass', isDrum: false },
  { index: 10, name: 'Warm Brass Ensemble', isDrum: false },
  { index: 11, name: 'Sine Arp Staccato', isDrum: false },
  { index: 12, name: 'Detuned Saw Chord', isDrum: false },
  { index: 13, name: 'Electro Slap Bass', isDrum: false },
  { index: 14, name: 'Ambient Crystal Pad', isDrum: false },
  { index: 15, name: 'RingMod Percussion', isDrum: false },
  { index: 16, name: '90s Groove Kit', isDrum: true },
  { index: 17, name: 'HipHop / LoFi Kit', isDrum: true },
  { index: 18, name: 'SynthPop 80s Kit', isDrum: true },
  { index: 19, name: 'Industrial Acid Kit', isDrum: true },
];

export function getFallbackPresetsForEngine(engineTypeIndex: number): Array<{ index: number; name: string }> {
  const desc = DEFAULT_ENGINE_CATALOG.find((e) => e.index === engineTypeIndex);
  if (desc?.typeId) {
    const sharedPresets = getEngineFactoryPresets(desc.typeId);
    if (sharedPresets.length > 0) return sharedPresets.map((name, index) => ({ index, name }));
  }
  const tid = desc?.typeId;
  if (tid === 'structured_rompler') return DEFAULT_ROMPLER_PRESETS.map((p) => ({ index: p.index, name: p.name }));
  if (tid === 'mcs48_synth') return ['Classic Square (MonoVoice)', 'Enhanced Wave (EnhancedVoice)', 'Tight Chiptune Lead'].map((name, index) => ({ index, name }));
  if (tid === 'la50_synth') {
    return [
      'Fantasia', 'Metal Harp', 'Jazz Guitar Duo', 'Arco Strings', 'Horn Section', 'Living Calliope', 'D-50 Voices', 'Slow Rotor',
      'DigitalNativeDance', 'Bass Marimba', 'Flute-Piano Duo', 'Combie Strings', 'Harpsichord Stabs', 'Griitttarr', 'Nylon Atmosphere', 'Synthetic Electric',
      'Breathy Chiffer', 'Gamelan Bell', 'Slap Brass', 'PressureMe Strings', 'Rich Brass', 'Pipe Solo', 'Soundtrack', 'Cathedral Organ',
      'Shamus Theme', 'Vibraphone', 'Basin Strat Blues', 'Pizzagogo', 'Flutish Brass', 'Pressure Me Lead', 'Spacious Sweep', 'Piano-Fifty',
      'Glass Voices', 'Hollowed Harp', 'Ethnic Session', 'Jete Strings', 'Stereo Polysynth', 'Tine Wave', 'Syn-Harmonium', 'Rock Organ',
      'Staccato Heaven', 'Oriental Bells', 'E-Bass and E-Piano', 'Legato Strings', 'JX Horns-Strings', 'Shakuhachi', 'Choir', 'Picked Guitar Duo',
      'Nightmare', 'Syn Marimba', 'Slap Bass n Brass', 'String Ensemble', 'Velo-Brass', 'Digital Cello', 'O K  Chorale', 'Pianissimo',
      'Intruder FX', 'Steel Pick', 'Synth Bass', 'Afterthought', 'Bones', 'Bottle Blower', 'Future Pad', 'PCM E-Piano',
    ].map((name, index) => ({ index, name }));
  }
  if (tid === 'jv880_synth') return JV880_FACTORY_NAMES.map((name, index) => ({ index, name }));
  if (tid === 'tb303_synth') {
    return [
      'Classic Silver 303', 'Hard Acid Squelch', 'Devilfish RAT Lead', 'Sub Square Dub',
      'Phuture 1987', 'Tokyo Resonant Saw', 'Liquid Bubble 303', 'Industrial Overdrive',
      'Plastic Square Pluck', 'Slow Filter Sweep', 'Detroit Rubber Bass', 'Screaming Diode',
      'Warm Analog Sub', 'Fast Decay Perc 303', 'Cyber Acid Slide', 'Clean Init 303',
    ].map((name, index) => ({ index, name }));
  }
  if (tid === 'emax_synth') {
    return ['Init Piano', 'Init Strings', 'Init Brass', 'Init Bass', 'Init Pad', 'Init Pluck', 'Init Organ', 'Init FX'].map((name, index) => ({ index, name }));
  }
  if (tid === 'abyssmind_synth') {
    return [
      'AbyssMind Init', 'Deep Pad', 'Juno Brass', 'Analog Bass',
      'Chorus Strings', 'Acid Lead', 'Warm Poly Keys', 'Drift Organ',
      'MS-20 Reso Pluck', 'Moog Sub Drone', 'Blade Brass', 'Glass Arp Pluck',
    ].map((name, index) => ({ index, name }));
  }
  if (tid === 'tr808_synth') {
    return ['808 Classic Kit', '808 Tight Kit'].map((name, index) => ({ index, name }));
  }
  if (tid === 'tr909_synth') {
    return ['909 Classic Dance Kit', '909 Punchy Techno Kit'].map((name, index) => ({ index, name }));
  }
  if (tid === 'tr_digital_synth') {
    return ['TR-707 Rhythm Kit', 'TR-727 Latin Percussion', 'TR-505 Compact Kit', 'TR-626 Tuned Kit', 'SP-12 Sampled Kit', 'DMX Punch Kit', 'RZ-1 Digital Kit', 'Oberheim DX Kit', 'Boss DR-550MKII Kit', 'Boss DR-660 Kit'].map((name, index) => ({ index, name }));
  }
  if (tid === 'minimoog_synth') {
    return ['Classic Lead', 'Fat Sub Bass', 'Plucked Staccato', 'Cosmic Noise FX'].map((name, index) => ({ index, name }));
  }
  if (tid === 'akai_s56_synth') {
    return ['Init Program', 'Grand Piano S5k', 'Warm Pad S6k', 'Acoustic Upright Bass'].map((name, index) => ({ index, name }));
  }
  if (tid === 'akai_s950_synth') {
    return ['Init S950 Tone', 'Crunchy 12-bit Kit', 'Oldschool Sub Bass', 'Classic Funk Stab'].map((name, index) => ({ index, name }));
  }
  if (tid === 'akai_s3k_synth') {
    return ['akai_s3k_init', 'akai_s3k_keys'].map((name, index) => ({ index, name }));
  }
  if (tid === 'akai_z48_synth') {
    return ['akai_z48_init', 'akai_z48_keys'].map((name, index) => ({ index, name }));
  }
  if (tid === 'roland_s7xx_synth') {
    return ['Init S7xx Patch', 'Warm Pad S770', 'Dark Strings S760', 'Bass Sample S750'].map((name, index) => ({ index, name }));
  }
  return [];
}

export interface McxRouteBadgeInfo {
  routeTag: string;
  engineTag: string;
  variant: 'int' | 'drum' | 'ext' | 'both';
  tooltip: string;
}

export function getShortEngineBadge(
  ps: McxPartUiState,
  catalog?: McxEngineDescriptorDto[]
): McxRouteBadgeInfo {
  const routeMode = ps.routeMode ?? 0;
  const engIdx = ps.engineTypeIndex ?? 0;
  const isDrum = ps.kind === 'drum_map';
  const chTag = `C${String(ps.midiChannel || 1).padStart(2, '0')}`;

  if (routeMode === 1 || engIdx === 1) {
    return {
      routeTag: 'EXT',
      engineTag: chTag,
      variant: 'ext',
      tooltip: `Ruta Externa MIDI (${chTag}) — Clic para configurar motor y ruta`,
    };
  }

  const desc = catalog?.find((e) => e.index === engIdx);
  const typeId = desc?.typeId || ps.engineTypeId || 'structured_rompler';
  const engineTag = typeId === 'structured_rompler'
    ? (isDrum ? 'DRM' : 'ROM')
    : (getEngineMetadata(typeId).shortBadge || typeId.slice(0, 3).toUpperCase());

  if (routeMode === 2) {
    return {
      routeTag: 'A+B',
      engineTag,
      variant: 'both',
      tooltip: `Capa Interna + MIDI Externo (${chTag}) — Clic para configurar`,
    };
  }

  const stemTag = (ps.stemOutBus !== undefined && ps.stemOutBus > 0) ? ` · Stem ${String(ps.stemOutBus + 1).padStart(2, '0')}` : '';
  return {
    routeTag: 'INT',
    engineTag,
    variant: isDrum ? 'drum' : 'int',
    tooltip: `Motor Interno (${engineTag}${stemTag}) — Clic para cambiar motor, formato o ruta MIDI`,
  };
}
