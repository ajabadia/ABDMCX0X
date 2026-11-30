import { describe, expect, it } from 'vitest';
import { getFallbackPresetsForEngine } from '../ui/McxEngineCatalogDefaults';
import { resolveTrDigitalCover } from './McxRomplerStateFlatten';

describe('TR Digital P4 en el host MCX0X', () => {
  it('expone los tres kits P4 en el indice de motor 11', () => {
    const names = getFallbackPresetsForEngine(11).map((p) => p.name);
    expect(names).toHaveLength(7);
    expect(names.slice(4)).toEqual(['SP-12 Sampled Kit', 'DMX Punch Kit', 'RZ-1 Digital Kit']);
  });

  it('resuelve caratulas vectoriales propias por indice y por nombre', () => {
    for (const [index, name] of [[4, 'SP-12 Sampled Kit'], [5, 'DMX Punch Kit'], [6, 'RZ-1 Digital Kit']] as const) {
      const cover = resolveTrDigitalCover(name, index);
      expect(cover.startsWith('data:image/svg+xml')).toBe(true);
      expect(resolveTrDigitalCover(name)).toBe(cover);
    }
    expect(resolveTrDigitalCover('TR-707 Rhythm Kit', 0)).toBe('/assets/models/roland-tr707.webp');
  });
});
