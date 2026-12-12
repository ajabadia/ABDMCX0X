// @vitest-environment node
/**
 * ABDMCX0X -- McxBankModalMigrate.test.ts
 * Tests Vitest: scopeModels, título por parte 1..16, delegación al bridge, cierre limpio.
 * Strictly < 200 lines.
 */

import { describe, expect, it, vi, beforeEach } from 'vitest';
import { UnifiedBankModal } from '@abdsynths/shared/components/BankManager/index.js';

const hoisted = vi.hoisted(() => ({
  mockListTree: vi.fn().mockResolvedValue({ items: [] }),
  mockOpen: vi.fn(),
  mockClose: vi.fn(),
  mockBridge: {
    onLoadSlot: vi.fn(),
    onLoadBank: vi.fn(),
  },
  mockOpenWorkspaceBackupModal: vi.fn(),
}));

vi.mock('@abdsynths/shared/utils/BanksStorage/index.js', () => {
  return {
    createWorkspaceStorageDriver: () => ({
      kind: 'mock',
      listTree: hoisted.mockListTree,
      listTree: async () => ({ items: [] }),
      readFile: async () => ({ ok: false }),
      writeFileAtomic: async () => ({ ok: true }),
      pickBanksRootDir: async () => ({}),
    }),
  };
});

vi.mock('@abdsynths/shared/components/BankManager/index.js', () => ({
  UnifiedBankModal: vi.fn().mockImplementation(() => ({
    open: hoisted.mockOpen,
    close: hoisted.mockClose,
    setWorkspaceData: vi.fn(),
  })),
  openWorkspaceBackupModal: hoisted.mockOpenWorkspaceBackupModal,
}));

vi.mock('@abdsynths/bank-manager-workspace', async (importOriginal) => {
  const actual = await importOriginal();
  return {
    ...actual,
    createWorkspaceBackup: vi.fn(() => new Uint8Array([0x50, 0x4b, 0x03, 0x04])),
    inspectBackupRestorePlan: vi.fn().mockResolvedValue({ manifest: {}, entries: [] }),
    applyWorkspaceBackup: vi.fn().mockResolvedValue({ applied: [], skipped: [], errors: [] }),
  };
});

import { openMcxUnifiedBankModal } from './McxBankModalMigrate';

function makeCtx(partIndex = 0) {
  return {
    partIndex,
    hostBridge: {},
    appState: {},
    getPartState: () => ({}),
    getPartPresets: () => undefined,
    onHostStateChanged: vi.fn(),
  };
}

describe('McxBankModalMigrate', () => {
  beforeEach(() => { vi.clearAllMocks(); });

  it('carga bancos con scopeModels [abd-mcx0x]', async () => {
    hoisted.mockListTree.mockResolvedValue({ items: [{ relPath: 'ABDSynths/ABDMCX0X/Banks/Factory/b1.abdbank', modelId: 'abd-mcx0x' }] });
    const ctx = makeCtx(0);
    const handle = await openMcxUnifiedBankModal(ctx);
    expect(handle.modal).toBeDefined();
    expect(typeof handle.close).toBe('function');
  });

  it('título por parte 1..16', async () => {
    for (let part = 0; part < 16; part += 1) {
      hoisted.mockListTree.mockResolvedValue({ items: [] });
      const ctx = makeCtx(part);
      await openMcxUnifiedBankModal(ctx);
      const opts = (UnifiedBankModal as any).mock.calls[part][0];
      expect(opts.title).toBe(`PART ${String(part + 1).padStart(2, '0')} — BANK MANAGER`);
      expect(opts.modelId).toBe('abd-mcx0x');
      expect(opts.scopeModels).toEqual(['abd-mcx0x']);
    }
  });

  it('delega onLoadSlot y onLoadBank al bridge, y cierre limpio', async () => {
    hoisted.mockListTree.mockResolvedValue({ items: [] });
    const ctx = makeCtx(3);
    const handle = await openMcxUnifiedBankModal(ctx);
    const opts = (UnifiedBankModal as any).mock.calls[0][0];
    expect(typeof opts.onLoadSlot).toBe('function');
    expect(typeof opts.onLoadBank).toBe('function');
    handle.close();
    expect(hoisted.mockClose).toHaveBeenCalled();
  });

  it('onOpenBackup llama openWorkspaceBackupModal con scopeModels [abd-mcx0x]', async () => {
    hoisted.mockListTree.mockResolvedValue({ items: [] });
    const ctx = makeCtx(0);
    const handle = await openMcxUnifiedBankModal(ctx);
    const opts = (UnifiedBankModal as any).mock.calls[0][0];
    expect(typeof opts.onOpenBackup).toBe('function');
    await opts.onOpenBackup();
    expect(hoisted.mockOpenWorkspaceBackupModal).toHaveBeenCalled();
    const callArg = hoisted.mockOpenWorkspaceBackupModal.mock.calls[0][0];
    expect(callArg.scopeModels).toEqual(['abd-mcx0x']);
    expect(typeof callArg.onCreateBackup).toBe('function');
    expect(typeof callArg.onInspectBackupPlan).toBe('function');
    expect(typeof callArg.onApplyBackup).toBe('function');
  });

  it('openWorkspaceBackupModal recibe models con abd-mcx0x', async () => {
    hoisted.mockListTree.mockResolvedValue({ items: [] });
    const ctx = makeCtx(0);
    const handle = await openMcxUnifiedBankModal(ctx);
    const opts = (UnifiedBankModal as any).mock.calls[0][0];
    expect(typeof opts.onOpenBackup).toBe('function');
    await opts.onOpenBackup();
    const backupOpts = hoisted.mockOpenWorkspaceBackupModal.mock.calls[0][0];
    expect(Array.isArray(backupOpts.models)).toBe(true);
    expect(backupOpts.models.length).toBe(1);
    expect(backupOpts.models[0].modelId).toBe('abd-mcx0x');
    expect(backupOpts.models[0].modelName).toBe('ABDMCX0X');
    expect(backupOpts.models[0].brand).toBe('ABDSynths');
  });
});
