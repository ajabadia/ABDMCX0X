/**
 * ABDMCX0X -- McxNavbar.ts (Slice 1)
 * Desktop menu bar built on @abdsynths/shared SynthNavBar + AboutDialog + History A/B controls.
 * Strict line limit: < 160 lines.
 */

import { createSynthNavBar } from '@abdsynths/shared/components';
import type { HistoryStatus } from '../app/McxHistoryManager';
import { getLocale, setLocale, t } from '../i18n/mcxI18n';
import { buildMcxNavbarMenus } from './McxNavbarMenus';
import { type ThemeFamilyKey, type ThemeManager } from './ThemeManager';

export interface McxNavbarCallbacks {
  themeMgr: ThemeManager;
  onNewProject?: () => void; onNewFromTemplate?: (tpl: 'empty' | 'factory' | 'starter8' | 'electronic' | 'live64') => void;
  onSaveProject?: () => void; onSaveProjectAs?: () => void; onOpenProject?: () => void;
  onUndo?: () => void; onRedo?: () => void; onToggleCompare?: () => void; onCaptureCompare?: () => void;
  onConfigureFolder: () => void; onOpenSettings: () => void; onOpenBankManager?: () => void;
  onSavePartPreset: () => void; onSaveMultiPreset: () => void; onLoadBank: () => void;
  onFactoryReset: () => void; onPanic: () => void; onEnableAudio: () => void; onToggleProbe: () => void;
  onOpenFxRack?: () => void; onOpenGlobalLfo?: () => void; onOpenPianoRoll?: () => void;
  onOpenGroove?: () => void; onOpenSong?: () => void; onOpenExport?: () => void; onOpenMidiLearn?: () => void;
  onOpenPerformance?: () => void; onOpenMegamix?: () => void; onOpenArp?: () => void;
  onOpenPads?: () => void; onOpenChords?: () => void; onOpenGlobalSession?: () => void;
  onOpenRoute?: () => void; onOpenSynth?: () => void; onOpenSysExInspector?: () => void;
  onOpenToneDrawer?: () => void;
  onSelectTab?: (tab: 'tone' | 'drums') => void;
}

export class McxNavbar {
  private container: HTMLElement;
  private cb: McxNavbarCallbacks;
  private navBar: ReturnType<typeof createSynthNavBar> | null = null;
  private centerMountEl: HTMLElement;
  private isCompact = typeof window !== 'undefined' ? window.innerWidth < 1380 : false;
  private audioStatus: { state: 'idle' | 'loading' | 'ready' | 'error'; detail?: string } = { state: 'idle' };
  private historyStatus: HistoryStatus = { canUndo: false, canRedo: false, undoCount: 0, redoCount: 0, compareMode: 'A', hasBaseline: false };

  constructor(container: HTMLElement, cb: McxNavbarCallbacks) {
    this.container = container;
    this.cb = cb;
    this.centerMountEl = document.createElement('div');
    this.centerMountEl.id = 'mcx-transport-mount';
    this.centerMountEl.className = 'mcx-navbar-transport';
    window.addEventListener('resize', () => {
      const nextCompact = window.innerWidth < 1380;
      if (nextCompact !== this.isCompact) {
        this.isCompact = nextCompact;
        (this.navBar as any)?.setMenus?.(buildMcxNavbarMenus(this.isCompact));
      }
    });
    this.mount();
  }

  public getTransportMount(): HTMLElement { return this.centerMountEl; }

  private createRightSlot(): HTMLElement {
    const slot = document.createElement('div');
    slot.className = 'mcx-nav-group';
    slot.innerHTML = `
      <span class="mcx-nav-hist-group">
        <button type="button" class="mcx-nav-hist-btn" id="mcx-btn-undo" title="${t('mcx.undo')} (Ctrl+Z)" aria-label="${t('mcx.undo')}" disabled>↶</button>
        <button type="button" class="mcx-nav-hist-btn" id="mcx-btn-redo" title="${t('mcx.redo')} (Ctrl+Y)" aria-label="${t('mcx.redo')}" disabled>↷</button>
        <button type="button" class="mcx-nav-hist-btn" id="mcx-btn-compare" title="${t('mcx.compareAB')} (Ctrl+Shift+B)" aria-label="${t('mcx.compareAB')}">A</button>
      </span>
      <button type="button" class="mcx-nav-perf-btn" id="mcx-btn-perf" title="${t('mcx.perfDeck')} (Ctrl+K)" aria-label="${t('mcx.perfDeck')}">PERF</button>
      <button type="button" class="mcx-nav-hist-btn" id="mcx-btn-scope" title="${t('mcx.scopeToggle')} (Ctrl+P)" aria-label="${t('mcx.scopeToggle')}">∿</button>
      <span class="mcx-nav-voices" id="mcx-nav-voices" title="${t('mcx.voicesActive')}" aria-label="${t('mcx.voicesActive')}">0/64 V</span>
      <button type="button" class="mcx-btn mcx-btn--audio" id="btn-audio" aria-label="${t('mcx.audioToggle')}"><span class="mcx-audio-led"></span><span class="mcx-audio-lbl">AUDIO</span></button>
    `;
    slot.querySelector('#mcx-btn-perf')?.addEventListener('click', () => this.cb.onOpenPerformance?.());
    slot.querySelector('#mcx-btn-scope')?.addEventListener('click', () => this.cb.onToggleProbe?.());
    slot.querySelector('#mcx-btn-undo')?.addEventListener('click', () => this.cb.onUndo?.());
    slot.querySelector('#mcx-btn-redo')?.addEventListener('click', () => this.cb.onRedo?.());
    slot.querySelector('#mcx-btn-compare')?.addEventListener('click', () => this.cb.onToggleCompare?.());
    slot.querySelector('#btn-audio')?.addEventListener('click', () => this.cb.onEnableAudio());
    return slot;
  }

  public closeMenu(): void { this.navBar?.closeDropdown?.(); }

  private dispatch(action: string, value?: unknown): void {
    try {
      const map: Record<string, (() => void) | undefined> = {
        newProject: () => this.cb.onNewProject?.(), template: () => this.cb.onNewFromTemplate?.(value as any),
        saveProject: () => this.cb.onSaveProject?.(), saveProjectAs: () => this.cb.onSaveProjectAs?.(),
        openProject: () => this.cb.onOpenProject?.(), undo: () => this.cb.onUndo?.(), redo: () => this.cb.onRedo?.(),
        toggleCompare: () => this.cb.onToggleCompare?.(), captureCompare: () => this.cb.onCaptureCompare?.(),
        openBankManager: () => this.cb.onOpenBankManager?.(), savePartPreset: () => this.cb.onSavePartPreset(),
        saveMultiPreset: () => this.cb.onSaveMultiPreset(), configureFolder: () => this.cb.onConfigureFolder(),
        openSettings: () => this.cb.onOpenSettings(), loadBank: () => this.cb.onLoadBank(),
        factoryReset: () => this.cb.onFactoryReset(), panic: () => this.cb.onPanic(),
        toggleScheme: () => this.cb.themeMgr.toggleScheme(), themeFamily: () => this.cb.themeMgr.setFamily(value as ThemeFamilyKey),
        openFxRack: () => this.cb.onOpenFxRack?.(), openGlobalLfo: () => this.cb.onOpenGlobalLfo?.(),
        openPianoRoll: () => this.cb.onOpenPianoRoll?.(), openGroove: () => this.cb.onOpenGroove?.(),
        openSong: () => this.cb.onOpenSong?.(), openExport: () => this.cb.onOpenExport?.(),
        openMidiLearn: () => this.cb.onOpenMidiLearn?.(), openPerformance: () => this.cb.onOpenPerformance?.(),
        openMegamix: () => this.cb.onOpenMegamix?.(), openArp: () => this.cb.onOpenArp?.(),
        openPads: () => this.cb.onOpenPads?.(), openChords: () => this.cb.onOpenChords?.(),
        openGlobalSession: () => this.cb.onOpenGlobalSession?.(), toggleProbe: () => this.cb.onToggleProbe(),
        openRoute: () => this.cb.onOpenRoute?.(), openSynth: () => this.cb.onOpenSynth?.(),
        openSysExInspector: () => this.cb.onOpenSysExInspector?.(),
        openToneDrawer: () => this.cb.onOpenToneDrawer?.(),
      };
      if (action === 'locale' && (value === 'es' || value === 'en')) setLocale(value);
      else if (action === 'tab' && (value === 'tone' || value === 'drums')) this.cb.onSelectTab?.(value);
      else map[action]?.();
    } finally {
      this.closeMenu();
    }
  }

  public mount(): void {
    this.navBar?.destroy?.();
    this.container.innerHTML = '';
    this.navBar = createSynthNavBar({
      container: this.container,
      locale: getLocale(),
      brand: { title: '', subtitle: '' },
      brandPosition: 'right',
      menus: buildMcxNavbarMenus(this.isCompact),
      centerSlot: this.centerMountEl,
      rightSlot: this.createRightSlot(),
      enableGlobalShortcuts: false,
      activeValues: { themeFamily: this.cb.themeMgr.getFamily(), locale: getLocale() },
      aboutDialog: {
        appName: 'ABDMCX0X', subtitle: t('mcx.subtitle'), version: '1.0.0',
        repo: 'ajabadia/ABDMCX0X', buildInfo: t('mcx.aboutBuildInfo'), author: 'ABDSynths', copyright: '© 2026 ABDSynths',
      },
      onAction: (action: string, value?: unknown) => this.dispatch(action, value),
    });
    this.sync();
  }

  public setVoiceCount(active: number, max = 64): void {
    const el = this.container.querySelector('#mcx-nav-voices');
    if (el) { el.textContent = `${active}/${max} V`; el.classList.toggle('is-busy', active > 0); }
  }

  public setAudioStatus(state: 'idle' | 'loading' | 'ready' | 'error', detail?: string): void {
    this.audioStatus = { state, detail };
    this.sync();
  }

  public setHistoryStatus(status: HistoryStatus): void {
    this.historyStatus = status;
    this.sync();
  }

  public sync(): void {
    const family = this.cb.themeMgr.getFamily();
    const btnUndo = this.container.querySelector('#mcx-btn-undo') as HTMLButtonElement | null;
    const btnRedo = this.container.querySelector('#mcx-btn-redo') as HTMLButtonElement | null;
    const btnCmp = this.container.querySelector('#mcx-btn-compare') as HTMLButtonElement | null;
    if (btnUndo) {
      btnUndo.disabled = !this.historyStatus.canUndo;
      btnUndo.title = this.historyStatus.undoLabel ? `${t('mcx.undo')}: ${this.historyStatus.undoLabel} (Ctrl+Z)` : `${t('mcx.undo')} (Ctrl+Z)`;
      btnUndo.setAttribute('aria-label', btnUndo.title);
    }
    if (btnRedo) {
      btnRedo.disabled = !this.historyStatus.canRedo;
      btnRedo.title = this.historyStatus.redoLabel ? `${t('mcx.redo')}: ${this.historyStatus.redoLabel} (Ctrl+Y)` : `${t('mcx.redo')} (Ctrl+Y)`;
      btnRedo.setAttribute('aria-label', btnRedo.title);
    }
    if (btnCmp) {
      const isB = this.historyStatus.compareMode === 'B';
      btnCmp.textContent = isB ? 'B' : 'A';
      btnCmp.classList.toggle('is-compare-b', isB);
      btnCmp.disabled = !this.historyStatus.hasBaseline;
      btnCmp.setAttribute('aria-pressed', isB ? 'true' : 'false');
    }
    const btnAudio = this.container.querySelector('#btn-audio') as HTMLButtonElement | null;
    if (btnAudio) {
      const { state, detail } = this.audioStatus;
      btnAudio.className = `mcx-btn mcx-btn--audio is-${state}`;
      const key = state === 'ready' ? 'mcx.audioReady' : state === 'loading' ? 'mcx.audioLoading' : state === 'error' ? 'mcx.audioError' : 'mcx.audioIdle';
      const full = detail && state === 'ready' ? `${t(key)} (${detail})` : t(key);
      btnAudio.title = `${full} · ${t('mcx.audioToggle')}`;
      btnAudio.setAttribute('aria-label', full);
      const shortRate = detail && detail.includes('Hz') ? `${Math.round(parseInt(detail.replace(/[^0-9]/g, '') || '48000', 10) / 1000)}k` : 'AUDIO';
      btnAudio.innerHTML = `<span class="mcx-audio-led"></span><span class="mcx-audio-lbl">${state === 'ready' ? shortRate : 'AUDIO'}</span>`;
    }
    this.navBar?.setActiveValues?.({ themeFamily: family, locale: getLocale() });
  }

  public showAbout(): void {
    this.dispatch('about');
  }
}
