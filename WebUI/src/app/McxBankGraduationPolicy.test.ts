/**
 * ABDMCX0X -- McxBankGraduationPolicy.test.ts
 * Verifica que los bancos graduados queden excluidos del structured_rompler base.
 */

import { describe, expect, it } from 'vitest';
import {
  isBankCompatibleWithEngine,
  resolveCanonicalBankEngines,
  stripBaseRomplerWhenGraduated,
} from './McxBankGraduationPolicy';

describe('McxBankGraduationPolicy', () => {
  it('elimina structured_rompler cuando existe un motor dedicado en compatibleEngines', () => {
    expect(stripBaseRomplerWhenGraduated(['structured_rompler', 'emax_synth'])).toEqual(['emax_synth']);
    expect(stripBaseRomplerWhenGraduated(['structured_rompler'])).toEqual(['structured_rompler']);
  });

  it('excluye del structured_rompler todos los bancos graduados incluso si su manifest interno es antiguo', () => {
    const graduatedSamples = [
      { filename: 'Roland_D50.abdbank', expected: 'la50_synth' },
      { filename: 'Roland_JV880.abdbank', expected: 'jv880_synth' },
      { filename: 'Roland_SR_JV80_04_Vintage_Synth.abdbank', expected: 'jv880_synth' },
      { filename: 'Roland_D70_V110.abdbank', expected: 'd70_synth' },
      { filename: 'Roland_U110_U220.abdbank', expected: 'u220_synth' },
      { filename: 'Roland_TR_Drums.abdbank', expected: 'mc303_synth' },
      { filename: 'Roland_TR707_Drums.abdbank', expected: 'tr_digital_synth' },
      { filename: 'Boss_DR550_MK2_Drums.abdbank', expected: 'tr_digital_synth' },
      { filename: 'Emu_SP12_Drums.abdbank', expected: 'tr_digital_synth' },
      { filename: 'Oberheim_DMX_Drums.abdbank', expected: 'tr_digital_synth' },
      { filename: 'Casio_RZ1_Drums.abdbank', expected: 'tr_digital_synth' },
      { filename: 'Roland_S550_Drums.abdbank', expected: 'roland_s7xx_synth' },
      { filename: 'emulator_I/Master/E1_001_Trombone_Trumpet.abdbank', expected: 'emulator1_synth' },
      { filename: 'Emu_HipHopProducer.abdbank', expected: 'emax_synth' },
      { filename: 'Emu_Proteus1_XR.abdbank', expected: 'emax_synth' },
      { filename: 'Access_Virus_B_Drums.abdbank', expected: 'mikrovius_synth' },
    ];

    for (const sample of graduatedSamples) {
      const engines = resolveCanonicalBankEngines({
        filename: sample.filename,
        manifestEngines: ['structured_rompler'],
      });
      expect(engines).toEqual([sample.expected]);
      expect(isBankCompatibleWithEngine({ filename: sample.filename, compatibleEngines: ['structured_rompler'] }, 'structured_rompler')).toBe(false);
      expect(isBankCompatibleWithEngine({ filename: sample.filename, compatibleEngines: engines }, sample.expected)).toBe(true);
    }
  });

  it('mantiene disponibles en structured_rompler los bancos huérfanos sin motor propio', () => {
    const orphans = [
      'Roland_SC55_GM.abdbank',
      'Roland_JD800_V101.abdbank',
      'Kawai_K1.abdbank',
      'Kawai_GMega.abdbank',
      'Yamaha_RM1x_Drums.abdbank',
      'Yamaha_RY30_Drums.abdbank',
      'Yamaha_MU2000_GrandPiano.abdbank',
      'TimGM6mb_GM.abdbank',
      'Acetone_Rhythm_Ace_Drums.abdbank',
    ];
    for (const fn of orphans) {
      expect(isBankCompatibleWithEngine({ filename: fn, compatibleEngines: ['structured_rompler'] }, 'structured_rompler')).toBe(true);
    }
  });
});
