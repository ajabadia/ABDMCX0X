import { describe, expect, it } from 'vitest';
import { getFallbackPresetsForEngine } from '../ui/McxEngineCatalogDefaults';
import { resolveTrDigitalCover } from './McxRomplerStateFlatten';

describe('TR Digital P4 en el host MCX0X', () => {
  it('expone los kits P4, DX y Boss en el indice de motor 11', () => {
    const names = getFallbackPresetsForEngine(11).map((p) => p.name);
    expect(names).toHaveLength(10);
    expect(names.slice(4)).toEqual(['SP-12 Sampled Kit', 'DMX Punch Kit', 'RZ-1 Digital Kit', 'Oberheim DX Kit', 'Boss DR-550MKII Kit', 'Boss DR-660 Kit']);
  });

  it('resuelve caratulas WebP optimizadas por indice y por nombre', () => {
    for (const [index, name, expected] of [
      [4, 'SP-12 Sampled Kit', '/assets/models/emu-sp12.webp'],
      [5, 'DMX Punch Kit', '/assets/models/oberheim-dmx.webp'],
      [6, 'RZ-1 Digital Kit', '/assets/models/casio-rz1.webp'],
      [7, 'Oberheim DX Kit', '/assets/models/oberheim-dx.webp'],
      [8, 'Boss DR-550MKII Kit', '/assets/models/boss-dr550-mkii.webp'],
      [9, 'Boss DR-660 Kit', '/assets/models/boss-dr660.webp'],
    ] as const) {
      const cover = resolveTrDigitalCover(name, index);
      expect(cover).toBe(expected);
      expect(resolveTrDigitalCover(name)).toBe(cover);
    }
    expect(resolveTrDigitalCover('TR-707 Rhythm Kit', 0)).toBe('/assets/models/roland-tr707.webp');
  });
});
