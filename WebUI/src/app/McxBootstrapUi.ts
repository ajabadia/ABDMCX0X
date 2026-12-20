/**
 * ABDMCX0X -- McxBootstrapUi.ts
 * UI element creation: modals, drawers, exporter, state.refs, scope, toneDrawer, bankRail, stepStrip.
 * Strict line limit: < 200 lines.
 */

import type { McxHostBridge, McxMidiDevicesDto } from '../bridge/McxHostBridge';
import type { McxAppState } from './McxAppState';
import type { ThemeManager } from '../ui/ThemeManager';
import { createProbeModal, createStudioModals } from './McxModalsFactory';
import { createMidiModals } from './McxMidiModalsFactory';
import { McxGlobalDrawer } from '../ui/McxGlobalDrawer';
import { McxSettingsModal } from '../ui/McxSettingsModal';
import { McxExportModal } from '../ui/McxExportModal';
import { McxScopeCanvas } from '../ui/McxScopeCanvas';
import { McxToneDrawer } from '../ui/McxToneDrawer';
import { McxBankRail } from '../ui/McxBankRail';
import { McxStepStrip } from '../ui/McxStepStrip';
import { McxQLinksBar } from '../ui/McxQLinksBar';
import { wireBankDropZone } from '../ui/McxPanels';
import { applyI18n, getLocale, t } from '../i18n/mcxI18n';
import { resetToEmptyProject, saveProjectToFile, openProjectFromFilePicker } from './McxProjectManager';
import { openSavePresetModal } from './McxModalsFactory';
import { mountMidiLearnWiring } from './McxMidiLearnWiring';
import { defaultChannelForSlot, findPartLocation, SLOTS_PER_BANK } from '../ui/McxBankLayout';
import { deserializeBankLayoutJson } from '../ui/McxBankLayoutJson';

export interface McxUiContext {
  probeModal: ReturnType<typeof createProbeModal>;
  settingsModal: ReturnType<typeof McxSettingsModal>;
  modals: ReturnType<typeof createStudioModals>;
  midiModals: ReturnType<typeof createMidiModals>;
  globalDrawer: ReturnType<typeof McxGlobalDrawer>;
  exportModal: ReturnType<typeof McxExportModal>;
  midiLearn: ReturnType<typeof mountMidiLearnWiring>;
  scopeView: ReturnType<typeof McxScopeCanvas> | null;
  onUndo: () => void;
  onRedo: () => void;
  onToggleCompare: () => void;
  onCaptureCompare: () => void;
  fileInput: HTMLInputElement | null;
  navHost: HTMLElement | null;
}

export function setupUi(
  state: McxAppState,
  bridge: McxHostBridge,
  themeMgr: ThemeManager,
): McxUiContext {
  const byId = (id: string) => document.getElementById(id);
  applyI18n(document.body);
  state.syncOctaveTooltips();
  const probeModal = createProbeModal(bridge, state);
  const settingsModal = new McxSettingsModal({
    bridge,
    onSettingsApplied: (s) => { state.globalSettings = s; state.updateLcdLine1(0); },
    onGlobalTransposeChange: (st) => state.refs.liveTranspose?.setGlobalTranspose(st),
    onScaleChange: (r, ty) => state.refs.liveTranspose?.setScale(r, ty),
  }, themeMgr);
  const modals = createStudioModals(bridge, state);
  const midiModals = createMidiModals(bridge, state);
  const globalDrawer = new McxGlobalDrawer({
    hostEl: document.body, bridge, setLcdLine2: state.setLcdLine2,
    onClose: () => byId('mcx-global-btn')?.classList.remove('is-active'),
    onOpenFxRack: () => modals.fxRackModal.toggle(),
    onMasterVolumeChange: (v) => state.refs.masterPanel?.setVolume(v),
    onGlobalTransposeChange: (st) => state.refs.liveTranspose?.setGlobalTranspose(st),
  });
  const fileInput = byId('bank-file-input') as HTMLInputElement | null;
  const navHost = byId('mcx-navbar-host');
  const onPanic = () => { bridge.allNotesOff(); state.setLcdLine2(t('mcx.allNotesOff')); };
  const onToggleProbe = () => probeModal?.toggle({
    theme: document.documentElement.getAttribute('data-theme'),
    locale: getLocale(),
    sampleRate: bridge.getSampleRate(),
    frequencyHz: state.globalSettings.masterTuneHz || 440,
  });
  const exportModal = new McxExportModal({ bridge, state, getSongState: () => state.refs.getSongState?.() ?? null });
  const midiLearn = mountMidiLearnWiring(bridge, state);
  const onOpenExport = () => exportModal.open();
  const onOpenMidiLearn = () => midiLearn.toggleDrawer(-1);
  let history: ReturnType<typeof import('./McxHistoryWiring').mountHistoryWiring> | null = null;
  const onUndo = () => { history?.undo(); };
  const onRedo = () => { history?.redo(); };
  const onToggleCompare = () => { history?.toggleCompare(); };
  const onCaptureCompare = () => { history?.captureBaseline(); };
  state.refs = {
    ...state.refs, settingsModal, globalDrawer, ...modals, ...midiModals,
    onPanic, onToggleProbe, onOpenExport, onOpenMidiLearn, onUndo, onRedo, onToggleCompare, onCaptureCompare,
    onNewProject: () => resetToEmptyProject(state, bridge),
    onSaveProject: () => saveProjectToFile(state, 'MCX0X_Project'),
    onOpenProject: () => openProjectFromFilePicker(state, bridge),
    onSavePreset: (multi: boolean) => openSavePresetModal(bridge, state, multi ? 'multi' : 'part'),
    onOpenBankFile: () => fileInput?.click(),
  };
  byId('mcx-solo-clear-btn')?.addEventListener('click', () => state.clearAllSolos());
  byId('mcx-unpin-bank-btn')?.addEventListener('click', () => state.togglePinActiveBank());
  byId('mcx-rename-bank-btn')?.addEventListener('click', () => state.openRenameBankDialog(state.bankLayout.activeBank));
  const dropZone = byId('mcx-workspace') || document.body;
  if (fileInput) wireBankDropZone(dropZone, fileInput, bridge, state.setLcdLine2, () => state.refs.synthModal?.refreshBrowser?.());
  const scopeCanvas = byId('mcx-scope-canvas') as HTMLCanvasElement | null;
  const scopeView = scopeCanvas ? new McxScopeCanvas(scopeCanvas) : null;
  if (scopeCanvas) {
    scopeCanvas.title = 'Osciloscopio / Sonda de Diagnóstico (Clic o Ctrl+P)';
    scopeCanvas.addEventListener('click', () => onToggleProbe());
  }
  const panelCbs = state.getPanelCallbacks();
  const mainCol = document.querySelector<HTMLElement>('.mcx-main-col');
  if (mainCol) {
    state.refs.toneDrawer = new McxToneDrawer({
      hostEl: mainCol, bridge,
      getPartState: (idx: number) => state.partsState[idx],
      setLcdLine2: state.setLcdLine2,
      getRackSlots: () => state.refs.rackColumn?.getSlots() ?? [],
      getSendTargets: () => state.refs.rackColumn?.getSendTargets() ?? [0, 1, 2, 3],
      onMountSlotEffect: (bay: number, chosen: any) => state.refs.rackColumn?.mountSlotEffect(bay, chosen),
      onSetSendTarget: (bus: number, bay: number) => state.refs.rackColumn?.setSendTarget(bus, bay),
      onOpen: () => state.refs.qlinksBar?.syncAutoContextFromUi(),
      onClose: () => { state.refreshPartList(); state.refs.qlinksBar?.syncAutoContextFromUi(); },
      onChangePartChannel: (idx: number, ch: number) => panelCbs.onChangePartChannel(idx, ch),
      onToggleFollowTranspose: (idx: number) => panelCbs.onToggleFollowTranspose(idx),
      onToggleMute: (idx: number) => panelCbs.onToggleMute(idx),
      onToggleSolo: (idx: number) => panelCbs.onToggleSolo(idx),
      onRouteModeChange: () => state.refreshPartList(),
      onOpenRouteModal: (idx: number) => state.refs.routeModal?.open(idx),
      onOpenPianoRoll: (idx: number) => panelCbs.onOpenPianoRollForPart?.(idx),
      onOpenGroove: (idx: number) => modals.grooveModal.open(idx),
      onOpenSynth: (idx: number) => state.refs.synthModal?.open(idx),
      onOpenArp: (idx: number) => midiModals.arpModal.toggle(idx),
      onOpenPads: (idx: number) => midiModals.padModal.toggle(idx),
      onOpenChords: (idx: number) => midiModals.chordModal.toggle(idx),
      onOpenMidiFx: (idx: number) => state.refs.midiFx?.toggle(idx),
      onOpenPerformance: (idx: number) => { if (state.focusedPart !== idx) state.focusPart(idx); state.refs.performanceModal?.open(); },
      onOpenSysExInspector: (idx: number) => state.refs.sysexInspector?.open(idx),
      onOpenMidiLearn: () => state.refs.onOpenMidiLearn?.(),
      onPartChanged: () => state.notifyPartMetadataChanged(state.focusedPart),
    });
  }
  const stripHost = byId('mcx-step-strip-host');
  if (stripHost) {
    state.refs.stepStrip = new McxStepStrip(stripHost, bridge, {
      getFocusedPart: () => state.focusedPart,
      setFocusedPart: (idx: number) => panelCbs.setFocusedPart(idx),
      getPartsState: () => state.partsState,
      getBankLayout: () => state.bankLayout,
      onToggleMute: (partIdx: number) => { panelCbs.onToggleMute(partIdx); state.refs.stepStrip?.refresh(); },
      onToggleSolo: (partIdx: number) => { panelCbs.onToggleSolo(partIdx); state.refs.stepStrip?.refresh(); },
      setLcdNotice: state.setLcdLine2,
    });
  }
  // Local bank layout restore (non-native)
  if (!bridge.isNative) {
    const savedLayout = bridge.loadLocalBankLayoutFallback();
    if (savedLayout) {
      state.bankLayout = deserializeBankLayoutJson(savedLayout);
      for (let b = 0; b < state.bankLayout.bankCount; ++b) {
        for (let s = 0; s < SLOTS_PER_BANK; ++s) {
          const pid = state.bankLayout.banks[b][s];
          if (pid === null || !state.partsState[pid]) continue;
          state.partsState[pid].enabled = true;
          if (pid >= 16) state.partsState[pid].midiChannel = defaultChannelForSlot(b, s);
        }
      }
      if (!findPartLocation(state.bankLayout, state.focusedPart)) {
        state.focusedPart = state.findFirstPlacedPart(state.bankLayout.activeBank);
      }
    }
  }
  // Bank rail
  const railHost = byId('mcx-bank-rail');
  if (railHost) {
    state.refs.bankRail = new McxBankRail(railHost, {
      onSelectBank: (bankIdx: number) => state.selectBank(bankIdx),
      onAddBank: () => state.addNewBank(),
      onDropPartOnBank: (fromBank: number, fromSlot: number, targetBank: number) => state.movePartSlot(fromBank, fromSlot, targetBank, -1),
      onToggleMuteBank: (bankIdx: number, immediate: boolean) => state.toggleLiveMuteBank(bankIdx, immediate),
      onToggleSoloBank: (bankIdx: number) => state.toggleLiveSoloBank(bankIdx),
      onClearAllSolos: () => state.clearAllSolos(),
      onClearAllBankMutes: () => state.clearAllBankMutes(),
      onRequestRenameBank: (bankIdx: number) => state.openRenameBankDialog(bankIdx),
      isMuteQuantized: () => Boolean(state.refs.isMuteQuantized?.()),
      onToggleMuteQuantized: () => state.refs.onToggleMuteQuantized?.(),
      getQueuedBankMutes: () => state.refs.getQueuedBankMutes?.() ?? new Set<number>(),
    });
  }
  state.refreshPartList();

  return { probeModal, settingsModal, modals, midiModals, globalDrawer, exportModal, midiLearn, scopeView, onUndo, onRedo, onToggleCompare, onCaptureCompare, fileInput, navHost };
}
