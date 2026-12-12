/**
 * ABDMCX0X -- McxWorkspaceDriver.ts
 * Adaptador del driver de workspace compartido (@abdsynths/shared + @abdsynths/bank-manager-workspace)
 * para cargar/guardar .abdbank y consultar el índice filtrado por scopeModels: ['abd-mcx0x'].
 * Strictly < 200 lines.
 */

import { createWorkspaceStorageDriver } from '@abdsynths/shared/utils/BanksStorage/index.js';
import { scanWorkspace, bytesToBase64, base64ToBytes } from '@abdsynths/bank-manager-workspace';
import type { McxHostBridge } from '../bridge/McxHostBridge';

const MCX0X_MODEL_ID = 'abd-mcx0x';

export interface McxWorkspaceBank {
  relPath: string;
  name: string;
  modelId: string;
  brand: string;
  modelName: string;
  kind: string;
  origin: string;
  coverHash?: string;
  coverDataUrl?: string | null;
  revision: number;
  contentHash?: string;
  outOfPlace?: boolean;
}

export interface McxWorkspaceDriver {
  readonly kind: string;
  listBanks(scopeModels?: string[]): Promise<McxWorkspaceBank[]>;
  readAbdbank(relPath: string): Promise<Uint8Array | null>;
  writeAbdbank(relPath: string, bytes: Uint8Array): Promise<boolean>;
  pickBanksRootDir(): Promise<void>;
}

const mcxModelCatalog = [{ modelId: MCX0X_MODEL_ID, modelName: 'ABDMCX0X', brand: 'ABDSynths' }];

const mcxRegistry = {
  decodeFile(_bytes: Uint8Array, hints: any) {
    return {
      modelId: hints?.folderModelId || null,
      confidence: hints?.folderModelId ? 'high' : 'none',
      bankName: String(hints?.relPath || '').split('/').pop() || '',
      formatId: 'abd_structured_rompler',
    };
  },
};

export function createMcxWorkspaceDriver(options: { driver?: unknown; bridge?: McxHostBridge } = {}): McxWorkspaceDriver {
  const driver = options.driver || createWorkspaceStorageDriver({});

  async function listBanks(scopeModels: string[] = [MCX0X_MODEL_ID]): Promise<McxWorkspaceBank[]> {
    const result = await scanWorkspace({ driver, registry: mcxRegistry, scopeModels, modelCatalog: mcxModelCatalog });
    return result.banks.map((b) => ({
      relPath: b.relPath,
      name: b.name,
      modelId: b.modelId || MCX0X_MODEL_ID,
      brand: b.brand || '',
      modelName: b.modelName || '',
      kind: b.kind || 'Banks',
      origin: b.origin || 'user',
      coverHash: b.coverHash,
      coverDataUrl: b.coverDataUrl ?? null,
      revision: b.revision || 1,
      contentHash: b.contentHash,
      outOfPlace: b.outOfPlace,
    }));
  }

  async function readAbdbank(relPath: string): Promise<Uint8Array | null> {
    const res = await driver.readFile?.(relPath, 'base64').catch(() => null);
    if (!res?.ok || !res.content) return null;
    return base64ToBytes(res.content);
  }

  async function writeAbdbank(relPath: string, bytes: Uint8Array): Promise<boolean> {
    const res = await driver.writeFileAtomic?.(relPath, bytesToBase64(bytes), 'base64').catch(() => null);
    return Boolean(res?.ok);
  }

  async function pickBanksRootDir(): Promise<void> {
    await driver.pickBanksRootDir?.().catch(() => null);
  }

  return { kind: (driver as { kind?: string }).kind || 'unknown', listBanks, readAbdbank, writeAbdbank, pickBanksRootDir };
}
