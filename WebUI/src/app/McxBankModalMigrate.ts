/**
 * ABDMCX0X -- McxBankModalMigrate.ts
 * Capa de lanzamiento Zero-Iframe: conecta UnifiedBankModal + createMcxWorkspaceDriver +
 * createMcxUnifiedBankBridge + scopeModels: ['abd-mcx0x']. No reemplaza McxBankDrawer todavía.
 * Strictly < 200 lines.
 */

import { openWorkspaceBackupModal, UnifiedBankModal } from '@abdsynths/shared/components/BankManager/index.js';
import { createWorkspaceStorageDriver } from '@abdsynths/shared/utils/BanksStorage/index.js';
import { createWorkspaceBackup, inspectBackupRestorePlan, applyWorkspaceBackup } from '@abdsynths/bank-manager-workspace';
import { createMcxWorkspaceDriver } from './McxWorkspaceDriver';
import { createMcxUnifiedBankBridge } from '../ui/McxUnifiedBankBridge';
import type { McxHostBridge } from '../bridge/McxHostBridge';
import type { McxAppState } from './McxAppState';
import type { McxPartUiState } from '../ui/McxMixerConsole';
import type { McxPartPresetsDto } from '../bridge/McxHostBridge';

export interface McxBankModalMigrateOptions {
  partIndex: number;
  hostBridge: McxHostBridge;
  appState: McxAppState;
  getPartState: () => McxPartUiState;
  getPartPresets: () => McxPartPresetsDto | undefined;
  onHostStateChanged?: () => void;
  locale?: string;
}

export interface McxBankModalHandle {
  modal: UnifiedBankModal;
  close: () => void;
}

export async function openMcxUnifiedBankModal(options: McxBankModalMigrateOptions): Promise<McxBankModalHandle> {
  const { partIndex, hostBridge, appState, getPartState, getPartPresets, onHostStateChanged, locale = 'es' } = options;

  const storageDriver = createWorkspaceStorageDriver({});
  const wsDriver = createMcxWorkspaceDriver({ driver: storageDriver, bridge: hostBridge });
  const banks = await wsDriver.listBanks(['abd-mcx0x']);

  const bridge = createMcxUnifiedBankBridge({
    partIndex,
    hostBridge,
    appState,
    getPartState,
    getPartPresets,
    onHostStateChanged,
  });

  const modal = new UnifiedBankModal({
    modelId: 'abd-mcx0x',
    locale,
    badge: 'ABDMCX0X',
    title: `PART ${String(partIndex + 1).padStart(2, '0')} — BANK MANAGER`,
    size: 'xl',
    mode: 'modal',
    closedby: 'any',
    closeLabel: locale === 'es' ? 'Cerrar' : 'Close',
    scopeModels: ['abd-mcx0x'],
    modelCatalog: [{ modelId: 'abd-mcx0x', modelName: 'ABDMCX0X', brand: 'ABDSynths' }],
    banks,
    onLoadSlot: bridge.onLoadSlot,
    onLoadBank: bridge.onLoadBank,
    onOpenBackup: () => openWorkspaceBackupModal({
      banks,
      scopeModels: ['abd-mcx0x'],
      models: [{ modelId: 'abd-mcx0x', modelName: 'ABDMCX0X', brand: 'ABDSynths' }],
      locale,
      onCreateBackup: ({ selectedModels, scopeModels }) => createWorkspaceBackup({ driver: storageDriver, scopeModels: ['abd-mcx0x'], selectedModels }),
      onInspectBackupPlan: (backupBytes) => inspectBackupRestorePlan({ driver: storageDriver, backupBytes, scopeModels: ['abd-mcx0x'] }),
      onApplyBackup: ({ backupBytes, selectedRelPaths, conflictStrategy }) => applyWorkspaceBackup({ driver: storageDriver, backupBytes, selectedRelPaths, conflictStrategy, scopeModels: ['abd-mcx0x'] }),
      onRestored: async () => {
        const b = await wsDriver.listBanks(['abd-mcx0x']);
        modal.setWorkspaceData({ banks: b });
      },
    }),
  });

  modal.open();

  return {
    modal,
    close: () => modal.close(),
  };
}
