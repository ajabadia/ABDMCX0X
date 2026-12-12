/**
 * ABDMCX0X -- McxEngineKindHelper.ts
 * Classification of sound engines: Algorithmic Synthesis vs Rompler/PCM.
 * Prevents unnecessary .abdbank loading and memory allocation for non-PCM engines.
 * Strictly < 100 lines. 0 #hex colors.
 */

import { isRegisteredAlgorithmicEngine } from '@abdsynths/shared/components/synth-engines';

export const ALGORITHMIC_ENGINE_TYPES = new Set<string>([
  'tb303_synth',
  'abyssmind_synth',
  'external_midi',
  'tr808_synth',
  'tr909_synth',
  'tr_digital_synth',
  'minimoog_synth',
]);

export function isAlgorithmicEngine(engineTypeId?: string): boolean {
  if (!engineTypeId) return false;
  return isRegisteredAlgorithmicEngine(engineTypeId)
    || ALGORITHMIC_ENGINE_TYPES.has(engineTypeId.toLowerCase());
}

export function requiresPcmWavePool(engineTypeId?: string, engineKind?: string): boolean {
  if (isAlgorithmicEngine(engineTypeId)) return false;
  const k = (engineKind || '').toLowerCase();
  if (k.includes('va') || k.includes('analog') || k.includes('synth_only')) return false;
  return true;
}
