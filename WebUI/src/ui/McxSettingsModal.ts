/**
 * ABDMCX0X -- McxSettingsModal.ts
 * Thin adapter over @abdsynths/shared/components createGlobalSettingsModal.
 * Wires I18n (ES/EN), 11/11 THEME_FAMILIES L/D, working dir & banks root.
 * No silent IndexedDB fallback. Strictly < 200 lines.
 */

import { createGlobalSettingsModal } from '@abdsynths/shared/components';
import type { McxHostBridge, McxMidiDevicesDto, McxSystemSettingsDto } from '../bridge/McxHostBridge';
import { getLocale, setLocale, t } from '../i18n/mcxI18n';
import { ThemeManager, THEME_FAMILIES } from './ThemeManager';

export interface SettingsModalCallbacks {
  bridge: McxHostBridge;
  onSettingsApplied: (settings: McxSystemSettingsDto) => void;
  onGlobalTransposeChange?: (st: number) => void;
  onScaleChange?: (root: number, type: number) => void;
}

export class McxSettingsModal {
  private readonly cb: SettingsModalCallbacks;
  private readonly themeMgr: ThemeManager;
  private state: McxSystemSettingsDto;
  private midiDevices: McxMidiDevicesDto = { isStandalone: true, inputs: [], outputs: [] };
  private globalTranspose = 0;
  private scaleRoot = 0;
  private scaleType = 0;
  private readonly gsm: ReturnType<typeof createGlobalSettingsModal>;

  constructor(cb: SettingsModalCallbacks, themeMgr: ThemeManager) {
    this.cb = cb;
    this.themeMgr = themeMgr;
    this.state = cb.bridge.loadLocalSettingsFallback();

    this.gsm = createGlobalSettingsModal({
      id: 'mcx-settings-dialog',
      size: 'md',
      initialState: {
        workingDirectory: this.state.workingDirectory,
        locale: this.state.locale ?? 'es',
        colorScheme: this.state.colorScheme ?? 'dark',
        themeFamily: this.state.themeFamily ?? 'ms2000',
      },
      getLocale: () => getLocale(),
      getScheme: () => this.themeMgr.getRenderedScheme(),
      getThemeFamily: () => this.themeMgr.getFamily(),
      getSampleRate: () => Math.round(this.cb.bridge.getSampleRate()),
      getMidiDevices: () => this.midiDevices,
      getAudioConfig: () => null,
      isNative: () => this.cb.bridge.isNative,
      chooseWorkingDir: () => this.cb.bridge.chooseWorkingDir?.() ?? Promise.resolve(''),
      pickBanksRootDir: () => this.cb.bridge.chooseWorkingDir?.() ?? Promise.resolve(''),
      getBanksRootDir: () => Promise.resolve(this.state.workingDirectory),
      sections: { workingDir: true, banksRoot: true, appearance: true, dspEngine: false, midi: true },
      onCommit: (next) => {
        this.state = { ...this.state, ...next };
        this.cb.bridge.updateSystemSettings(this.state);
        this.cb.onSettingsApplied(this.getState());
      },
      onLocaleChange: (locale) => { setLocale(locale); this.state.locale = locale; },
      onSchemeChange: (scheme) => { this.themeMgr.setScheme(scheme as 'light' | 'dark'); },
      onThemeFamilyChange: (fam) => { this.themeMgr.setFamily(fam); this.state.themeFamily = fam; },
      onClose: () => {},
    });
  }

  public getState(): McxSystemSettingsDto { return { ...this.state }; }

  public syncGlobalTranspose(st: number): void {
    this.globalTranspose = Math.max(-24, Math.min(24, Math.round(st)));
  }

  public syncScale(root: number, type: number): void {
    this.scaleRoot = ((Math.round(root) % 12) + 12) % 12;
    this.scaleType = Math.max(0, Math.min(14, Math.round(type)));
  }

  public syncFromHost(next: McxSystemSettingsDto): void {
    this.state = { ...this.state, ...next };
    this.gsm.syncFromHost(next);
    this.cb.onSettingsApplied(this.getState());
  }

  public setMidiDevices(dto: McxMidiDevicesDto): void {
    this.midiDevices = dto;
  }

  public refreshLocale(): void { this.gsm.render(); }

  public open(): void {
    this.cb.bridge.refreshMidiDevices();
    this.gsm.open();
  }

  public toggle(): void { this.gsm.open(); }

  public close(): void { this.gsm.close(); }

  public syncTheme(): void {
    const theme = document.documentElement.getAttribute('data-theme');
    const shell = this.gsm.getDialogShell();
    if (theme && shell?.dialog) shell.dialog.setAttribute('data-theme', theme);
  }

  public destroy(): void { this.gsm.destroy(); }
}
