/**
 * ABDMCX0X -- WebUI main.ts
 * Application bootstrap orchestrating @abdsynths/shared styles, bridge, drawers, and telemetry.
 */

import '@abdsynths/shared/styles';
import '@abdsynths/shared/styles/components/wheels.css';
import '@abdsynths/shared/styles/components/kbd-buttons.css';
import '@abdsynths/shared/diagnostic-probe/styles';
import '@abdsynths/midi-keyb/keyboard.css';
import '@abdsynths/shared/styles/components/step-button-strip.css';
import '@abdsynths/shared/styles/components/mpc-pad-matrix.css';
import '@abdsynths/shared/styles/components/multi-bus-fx-rack.css';
import '@abdsynths/shared/styles/components/fx-picker.css';
import '@abdsynths/shared/styles/components/fx-faceplates.css';
import '@abdsynths/shared/styles/components/global-lfo-modal.css';
import '@abdsynths/shared/styles/components/compact-transport-bar.css';
import '@abdsynths/shared/styles/components/compact-stereo-vu.css';
import '@abdsynths/shared/styles/components/piano-roll.css';
import '@abdsynths/shared/styles/components/groove-shuffle.css';
import '@abdsynths/shared/styles/components/midi-learn.css';
import '@abdsynths/shared/styles/components/modal-dialog.css';
import '@abdsynths/shared/components/MidiFaceplates/styles/midi-faceplates.css';
import '@abdsynths/shared/styles/components/chord-modal.css';
import '@abdsynths/shared/styles/components/control-sequencer-modal.css';
import './styles/mcx0x.css';

import { McxHostBridge } from './bridge/McxHostBridge';
import { applyI18n, getLocale, onLocaleChange, t } from './i18n/mcxI18n';
import { ThemeManager, type ThemeFamilyKey } from './ui/ThemeManager';
import { McxNavbar } from './ui/McxNavbar';
import { McxAppState } from './app/McxAppState';
import { bindGlobalShortcuts, bindTelemetry, mountKeyboardDock } from './app/McxInputAndTelemetry';
import { buildProbeDestinations } from './app/McxModalsFactory';
import { hydrateSessionState, parseLibraryCatalogJson } from './app/McxSessionHydrator';
import { createMidiModals } from './app/McxMidiModalsFactory';
import { bindNativeSysexBankHydrator, requestMissingNativeSysexBanks } from './app/McxNativeSysexBankHydrator';
import { bootstrapSoundBanks } from './app/McxSoundBankBootstrap';
import { mountMultiEngineUi } from './app/McxMultiEngineWiring';
import { mountMidiFxWiring } from './app/McxMidiFxWiring';
import { mountSongAndScenesUi } from './app/McxSongWiring';
import { mountRackAndMasterUi } from './app/McxRackAndMasterWiring';
import { McxExportModal } from './ui/McxExportModal';
import { McxQLinksBar } from './ui/McxQLinksBar';
import { openMcxUnifiedBankModal } from './app/McxBankModalMigrate';
import { mountHistoryWiring } from './app/McxHistoryWiring';
import { applyStarterTemplate, openProjectFromFilePicker, resetToEmptyProject, saveProjectToFile } from './app/McxProjectManager';
import { openSavePresetModal } from './app/McxModalsFactory';
import { setupUi, type McxUiContext } from './app/McxBootstrapUi';

const bridge = new McxHostBridge(), themeMgr = new ThemeManager(), state = new McxAppState(bridge);

function initApp(): void {
  const ui = setupUi(state, bridge, themeMgr);
  const { settingsModal, modals, midiModals, globalDrawer, exportModal, midiLearn,
    scopeView, onUndo, onRedo, onToggleCompare, onCaptureCompare, navHost, fileInput } = ui;

  const navbar = navHost ? new McxNavbar(navHost, {
    themeMgr,
    onNewProject: () => resetToEmptyProject(state, bridge),
    onNewFromTemplate: (tpl: any) => applyStarterTemplate(tpl, state, bridge),
    onSaveProject: () => saveProjectToFile(state, 'MCX0X_Project'),
    onUndo, onRedo, onToggleCompare, onCaptureCompare,
    onSaveProjectAs: () => {
      const name = window.prompt(getLocale() === 'es' ? 'Nombre del proyecto:' : 'Project name:', 'My_Track');
      if (name) saveProjectToFile(state, name.trim());
    },
    onOpenProject: () => openProjectFromFilePicker(state, bridge),
    onConfigureFolder: () => (bridge.isNative ? bridge.chooseWorkingDir() : settingsModal.open()),
    onOpenSettings: () => settingsModal.toggle(),
    onSavePartPreset: () => openSavePresetModal(bridge, state, 'part'),
    onSaveMultiPreset: () => openSavePresetModal(bridge, state, 'multi'),
    onLoadBank: () => fileInput?.click(),
    onFactoryReset: () => {
      state.resetToFactoryLayout(); bridge.resetToFactory();
      bridge.requestPartEngineState(state.focusedPart); bridge.requestPartPresets(state.focusedPart);
      state.setLcdLine2(t('mcx.factoryReset'));
    },
    onPanic: () => { bridge.allNotesOff(); state.setLcdLine2(t('mcx.allNotesOff')); },
    onEnableAudio: () => { void bridge.enableAudio(); },
    onToggleProbe: () => ui.probeModal?.toggle({
      theme: document.documentElement.getAttribute('data-theme'),
      locale: getLocale(),
      sampleRate: bridge.getSampleRate(),
      frequencyHz: state.globalSettings.masterTuneHz || 440,
    }),
    onOpenExport: () => exportModal.open(),
    onOpenMidiLearn: () => midiLearn.toggleDrawer(-1),
    onOpenFxRack: () => modals.fxRackModal.toggle(),
    onOpenGlobalLfo: () => modals.globalLfoModal.toggle(),
    onOpenPianoRoll: () => { state.syncPianoRollForPart(state.focusedPart); modals.pianoRollModal.toggle(); },
    onOpenGroove: () => modals.grooveModal.open(-1),
    onOpenSong: () => state.refs.toggleSongDrawer?.(),
    onOpenPerformance: () => state.refs.performanceModal?.toggle(),
    onOpenMegamix: () => state.refs.megamixModal?.toggle(),
    onOpenArp: () => midiModals.arpModal.toggle(state.focusedPart),
    onOpenPads: () => midiModals.padModal.toggle(state.focusedPart),
    onOpenChords: () => midiModals.chordModal.toggle(state.focusedPart),
    onOpenMidiFx: () => state.refs.midiFx?.toggle(state.focusedPart),
    onOpenGlobalSession: () => globalDrawer.toggle(),
    onOpenRoute: () => state.refs.routeModal?.open(state.focusedPart),
    onOpenSynth: () => state.refs.synthModal?.open(state.focusedPart),
    onOpenSysExInspector: () => state.refs.sysexInspector?.open(state.focusedPart),
    onOpenMidiMonitor: () => state.refs.midiFx?.toggleMonitor?.(),
    onOpenToneDrawer: () => state.refs.toneDrawer?.toggle(state.focusedPart),
    onOpenBankManager: () => { void openMcxUnifiedBankModal({
      partIndex: state.focusedPart ?? 0, hostBridge: bridge, appState: state,
      getPartState: () => state.partsState[state.focusedPart ?? 0],
      getPartPresets: () => undefined,
    }); },
  }) : null;
  state.refs.navbar = navbar;

  mountRackAndMasterUi(bridge, state, modals, globalDrawer);
  mountMultiEngineUi(bridge, state, themeMgr);
  mountMidiFxWiring(bridge, state);
  mountSongAndScenesUi(bridge, state);
  const qlinksHost = document.getElementById('mcx-qlinks-host'), qlinksBtn = document.getElementById('mcx-qlinks-btn');
  if (qlinksHost) state.refs.qlinksBar = new McxQLinksBar({ hostEl: qlinksHost, bridge, state, toggleBtn: qlinksBtn });

  themeMgr.onChange((_f, _sc, themeId) => {
    ui.probeModal?.setTheme(themeId); settingsModal.syncTheme(); scopeView?.draw();
    navbar?.sync(); state.refs.routeModal?.syncTheme(); state.refs.synthModal?.syncTheme();
  });
  bridge.onPartPatternState((part: number, json: string) => state.loadRecordedPatternFromHost(part, json));
  bridge.onSessionState((dto: any) => hydrateSessionState(state, dto));
  bindNativeSysexBankHydrator(() => state.refs.synthModal?.refreshBrowser?.());
  bridge.onLibraryCatalog((json: string) => {
    const items = parseLibraryCatalogJson(json);
    requestMissingNativeSysexBanks(bridge, items);
    state.refs.synthModal?.refreshBrowser?.();
  });
  bridge.onSystemSettings((s: any) => {
    state.globalSettings = s;
    if (s.themeFamily) themeMgr.setFamily(s.themeFamily as ThemeFamilyKey);
    settingsModal.syncFromHost(s);
    if (s.standaloneBpm) {
      state.refs.masterPanel?.setBpm(s.standaloneBpm);
      modals.fxRackModal.setBpm(s.standaloneBpm);
      modals.globalLfoModal.setBpm(s.standaloneBpm);
      midiModals.padModal.setBpm(s.standaloneBpm);
      state.refs.midiFx?.setBpm(s.standaloneBpm);
    }
    state.updateLcdLine1(0);
  });
  let lastMidiDevicesKey = '';
  bridge.onMidiDevices((dto: any) => {
    state.midiDevices = dto; settingsModal.setMidiDevices(dto);
    state.refs.routeModal?.setMidiDevices(dto); midiLearn.onMidiDevices(dto);
    const nextKey = JSON.stringify(dto);
    if (nextKey !== lastMidiDevicesKey) { lastMidiDevicesKey = nextKey; state.refreshPartList(); }
  });
  bridge.onAudioStatus((status: any, detail?: string) => {
    navbar?.setAudioStatus(status, detail);
    if (status === 'ready') {
      scopeView?.setSampleRate?.(bridge.getSampleRate());
      bridge.refreshMidiDevices();
      if (!bridge.isNative) {
        state.syncBankLayoutToHost();
        const sc = bridge.loadLocalSidechainFallback();
        if (sc) bridge.setSidechainConfig(sc);
      }
    }
    if (status === 'error' && detail) state.setLcdLine2(`WASM ERR: ${detail}`);
  });
  onLocaleChange(() => {
    const loc = getLocale() === 'en' ? 'en' : 'es';
    applyI18n(document.body); state.syncOctaveTooltips();
    ui.probeModal?.setLocale(getLocale());
    ui.probeModal?.setDestinations(buildProbeDestinations());
    settingsModal.refreshLocale(); globalDrawer.refreshLocale(); navbar?.mount();
    state.updateLcdLine1(0); state.refreshPartList();
    state.refs.toneDrawer?.setLocale(loc); state.refs.refreshSongLocale?.();
    state.refs.routeModal?.setLocale(); state.refs.synthModal?.setLocale(loc);
    modals.fxRackModal.setLocale(getLocale()); modals.globalLfoModal.setLocale(getLocale());
    modals.pianoRollModal.setLocale(getLocale()); modals.grooveModal.setLocale(getLocale());
    midiModals.padModal.setLocale(loc); midiModals.arpModal.setLocale(loc);
    state.refs.midiFx?.setLocale(loc);
  });
  themeMgr.apply();
  if (!bridge.isNative) bridge.updateSystemSettings(state.globalSettings);
  state.uploadInitialPatterns();
  bindGlobalShortcuts(state); mountKeyboardDock(bridge, state);
  bindTelemetry(bridge, state, scopeView ?? undefined);
  mountHistoryWiring({ state, bridge, onStatusChange: (st: any) => navbar?.setHistoryStatus(st) });
  bridge.refreshMidiDevices();
  void bootstrapSoundBanks(bridge, state);
  bridge.notifyReady(); document.body.classList.add('is-ready');
}

if (document.readyState === 'loading') window.addEventListener('DOMContentLoaded', initApp);
else initApp();
