/**
 * ABDMCX0X -- McxBankInteractionsFixtures.ts
 * Shared harness for the mixer interaction suites: bridge stub, app state, bank rail and step strip.
 * Not a suite: vitest only collects `*.test.ts`.
 */

import { vi } from 'vitest';
import { McxAppState } from '../app/McxAppState';
import type { McxHostBridge } from '../bridge/McxHostBridge';
import { setLocale } from '../i18n/mcxI18n';
import { McxBankRail } from './McxBankRail';
import { McxStepStrip } from './McxStepStrip';

export function createBridgeMock() {
  return {
    isNative: true,
    loadLocalSettingsFallback: () => ({
      workingDirectory: '',
      maxPolyphony: 64,
      masterTuneHz: 440,
      standaloneBpm: 120,
    }),
    setBankLayout: vi.fn(),
    setParam: vi.fn(),
    setPartPresetName: vi.fn(),
    requestPartEngineState: vi.fn(),
  };
}

export function resetMixerState(): void {
  document.body.innerHTML = '';
  localStorage.clear();
  setLocale('es');
}

export function mountMixerHarness() {
  document.body.innerHTML = `
    <div id="lcd-line1"></div>
    <div id="lcd-line2"></div>
    <section id="mcx-step-strip-host"></section>
    <aside id="mcx-bank-rail"></aside>
    <span id="mcx-active-bank-pill"></span>
    <button type="button" id="mcx-rename-bank-btn"></button>
    <button type="button" id="mcx-unpin-bank-btn" hidden></button>
    <button type="button" id="mcx-solo-clear-btn" hidden></button>
    <div class="mcx-mixer-console" id="part-list"></div>
  `;

  const bridge = createBridgeMock();
  const state = new McxAppState(bridge as unknown as McxHostBridge);
  const cbs = state.getPanelCallbacks();

  const railHost = document.getElementById('mcx-bank-rail')!;
  const stripHost = document.getElementById('mcx-step-strip-host')!;
  const unpinBtn = document.getElementById('mcx-unpin-bank-btn')!;
  const renameBtn = document.getElementById('mcx-rename-bank-btn')!;

  unpinBtn.addEventListener('click', () => state.togglePinActiveBank());
  renameBtn.addEventListener('click', () => state.openRenameBankDialog(state.bankLayout.activeBank));

  state.refs.bankRail = new McxBankRail(railHost, {
    onSelectBank: (bankIdx) => state.selectBank(bankIdx),
    onAddBank: () => state.addNewBank(),
    onDropPartOnBank: (fromBank, fromSlot, targetBank) => state.movePartSlot(fromBank, fromSlot, targetBank, -1),
    onToggleMuteBank: (bankIdx) => state.toggleLiveMuteBank(bankIdx),
    onToggleSoloBank: (bankIdx) => state.toggleLiveSoloBank(bankIdx),
    onClearAllSolos: () => state.clearAllSolos(),
    onClearAllBankMutes: () => state.clearAllBankMutes(),
    onRequestRenameBank: (bankIdx) => state.openRenameBankDialog(bankIdx),
  });

  state.refs.stepStrip = new McxStepStrip(stripHost, bridge as unknown as McxHostBridge, {
    getFocusedPart: () => state.focusedPart,
    setFocusedPart: (idx) => cbs.setFocusedPart(idx),
    getPartsState: () => state.partsState,
    getBankLayout: () => state.bankLayout,
    onToggleMute: (partIdx) => {
      cbs.onToggleMute(partIdx);
      state.refs.stepStrip?.refresh();
    },
    onToggleSolo: (partIdx) => {
      cbs.onToggleSolo(partIdx);
      state.refs.stepStrip?.refresh();
    },
    setLcdNotice: state.setLcdLine2,
  });

  state.refreshPartList();

  return {
    bridge,
    state,
    railHost,
    stripHost,
    partList: document.getElementById('part-list')!,
    pill: document.getElementById('mcx-active-bank-pill')!,
    unpinBtn,
  };
}
