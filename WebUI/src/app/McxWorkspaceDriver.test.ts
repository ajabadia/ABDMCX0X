// @vitest-environment node
/**
 * ABDMCX0X -- McxWorkspaceDriver.test.ts
 * Tests Vitest en memoria del adaptador de workspace (sin disco real).
 * Strictly < 200 lines.
 */

import { describe, expect, it } from 'vitest';
import { createMcxWorkspaceDriver } from './McxWorkspaceDriver';

function createMemoryDriver() {
  const files = new Map<string, { bytes: Uint8Array; mtimeMs: number }>();
  let tick = 1000;
  return {
    kind: 'memory',
    async listTree({ scopeModels = [] }: { scopeModels?: string[] } = {}) {
      // scanWorkspace hace el filtrado por effectiveModelId internamente; listTree devuelve todos los items
      const items: Array<{ relPath: string; name: string; ext: string; sizeBytes: number; mtimeMs: number; modelId?: string }> = [];
      for (const [relPath, rec] of files.entries()) {
        if (relPath.startsWith('_meta/')) continue;
        const fname = relPath.split('/').pop()!;
        if (fname === 'library.json' || fname.endsWith('.webp') || fname.endsWith('.meta.json')) continue;
        const dot = fname.lastIndexOf('.');
        items.push({ relPath, name: fname, ext: dot >= 0 ? fname.slice(dot) : '', sizeBytes: rec.bytes.length, mtimeMs: rec.mtimeMs, modelId: relPath.split('/')[0] });
      }
      return { ok: true, items };
    },
    async readFile(relPath: string, encoding = 'base64') {
      const rec = files.get(relPath);
      if (!rec) return { ok: false, error: 'Not found' };
      const content = encoding === 'utf8' ? new TextDecoder().decode(rec.bytes) : btoa(String.fromCharCode(...rec.bytes));
      return { ok: true, relPath, encoding, content };
    },
    async writeFileAtomic(relPath: string, content: string, encoding = 'utf8') {
      const bytes = encoding === 'utf8' ? new TextEncoder().encode(String(content)) : Uint8Array.from(atob(content), (c) => c.charCodeAt(0));
      files.set(relPath, { bytes, mtimeMs: ++tick });
      return { ok: true, relPath };
    },
    async pickBanksRootDir() { return { ok: true }; },
  };
}

describe('McxWorkspaceDriver', () => {
  it('listBanks filtra solo .abdbank y respeta scopeModels [abd-mcx0x]', async () => {
    const mem = createMemoryDriver();
    await mem.writeFileAtomic('ABDSynths/ABDMCX0X/Banks/Factory/test.abdbank', btoa('PCM_DATA_1'), 'base64');
    await mem.writeFileAtomic('roland-juno60/banks/user/test2.abdbank', btoa('PCM_DATA_2'), 'base64');
    const drv = createMcxWorkspaceDriver({ driver: mem });
    const banks = await drv.listBanks(['abd-mcx0x']);
    expect(banks.length).toBe(1);
    expect(banks[0].relPath).toBe('ABDSynths/ABDMCX0X/Banks/Factory/test.abdbank');
    expect(banks[0].modelId).toBe('abd-mcx0x');
  });

  it('listBanks con scopeModels vacío devuelve todos los .abdbank', async () => {
    const mem = createMemoryDriver();
    await mem.writeFileAtomic('ABDSynths/ABDMCX0X/Banks/Factory/A.abdbank', btoa('A'), 'base64');
    await mem.writeFileAtomic('roland-juno60/banks/user/B.abdbank', btoa('B'), 'base64');
    const drv = createMcxWorkspaceDriver({ driver: mem });
    const banks = await drv.listBanks([]);
    expect(banks.length).toBe(2);
  });

  it('readAbdbank y writeAbdbank hacen round-trip de bytes', async () => {
    const mem = createMemoryDriver();
    const drv = createMcxWorkspaceDriver({ driver: mem });
    const original = new Uint8Array([0x50, 0x4b, 0x03, 0x04, 1, 2, 3]);
    await expect(drv.writeAbdbank('ABDSynths/ABDMCX0X/Banks/Factory/Test.abdbank', original)).resolves.toBe(true);
    const readBack = await drv.readAbdbank('ABDSynths/ABDMCX0X/Banks/Factory/Test.abdbank');
    expect(readBack).toEqual(original);
  });

  it('readAbdbank de archivo inexistente retorna null', async () => {
    const mem = createMemoryDriver();
    const drv = createMcxWorkspaceDriver({ driver: mem });
    const res = await drv.readAbdbank('no-existe.abdbank');
    expect(res).toBeNull();
  });

  it('kind reporta el tipo de driver subyacente', async () => {
    const mem = createMemoryDriver();
    const drv = createMcxWorkspaceDriver({ driver: mem });
    expect(drv.kind).toBe('memory');
  });
});
