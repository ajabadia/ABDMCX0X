/**
 * ABDMCX0X -- McxSettingsModal.ts
 * Canonical WebFrame createModalDialog: Level-1 Global Synth Settings (< 175 lines).
 * 100% tokenized CSS & ABDShared tokens.
 */

import { createModalDialog, type ModalDialogInstance } from '@abdsynths/shared/components';
import type { McxHostBridge, McxMidiDevicesDto, McxSystemSettingsDto } from '../bridge/McxHostBridge';
import { buildSettingsModalHtml } from './McxSettingsModalView';
import { t } from '../i18n/mcxI18n';

export interface SettingsModalCallbacks {
  bridge: McxHostBridge;
  onSettingsApplied: (settings: McxSystemSettingsDto) => void;
  onGlobalTransposeChange?: (st: number) => void;
  onScaleChange?: (root: number, type: number) => void;
}

export class McxSettingsModal {
  private shell: ModalDialogInstance;
  private cb: SettingsModalCallbacks;
  private state: McxSystemSettingsDto;
  private midiDevices: McxMidiDevicesDto = { isStandalone: true, inputs: [], outputs: [] };
  private globalTranspose = 0;
  private scaleRoot = 0;
  private scaleType = 0;

  constructor(cb: SettingsModalCallbacks) {
    this.cb = cb;
    this.state = cb.bridge.loadLocalSettingsFallback();
    this.shell = createModalDialog({
      id: 'mcx-settings-dialog',
      badge: t('mcx.settingsBadge') || 'CONFIG',
      title: t('mcx.settingsTitle') || 'GLOBAL SYNTH SETTINGS',
      className: 'mcx-settings-dialog',
      size: 'md',
      mode: 'modal',
      closedby: 'any',
      closeLabel: t('mcx.close'),
    });

    this.render();
  }

  public getState(): McxSystemSettingsDto { return { ...this.state }; }

  public syncGlobalTranspose(st: number): void {
    this.globalTranspose = Math.max(-24, Math.min(24, Math.round(st)));
    const lbl = this.shell.body.querySelector('#val-trans');
    const transIn = this.shell.body.querySelector('#set-trans') as HTMLInputElement | null;
    if (lbl) lbl.textContent = `${this.globalTranspose > 0 ? '+' : ''}${this.globalTranspose} st`;
    if (transIn) transIn.value = String(this.globalTranspose);
  }

  public syncScale(root: number, type: number): void {
    this.scaleRoot = ((Math.round(root) % 12) + 12) % 12;
    this.scaleType = Math.max(0, Math.min(14, Math.round(type)));
    const rSel = this.shell.body.querySelector('#set-scale-root') as HTMLSelectElement | null;
    const tSel = this.shell.body.querySelector('#set-scale-type') as HTMLSelectElement | null;
    if (rSel) rSel.value = String(this.scaleRoot);
    if (tSel) tSel.value = String(this.scaleType);
  }

  public syncFromHost(next: McxSystemSettingsDto): void {
    this.state = { ...this.state, ...next };
    this.render();
    this.cb.onSettingsApplied(this.getState());
  }

  public setMidiDevices(dto: McxMidiDevicesDto): void {
    this.midiDevices = dto;
    if (this.shell.isOpen()) this.render();
  }

  public refreshLocale(): void {
    this.shell.titleEl.textContent = t('mcx.settingsTitle') || 'GLOBAL SYNTH SETTINGS';
    this.shell.badgeEl.textContent = t('mcx.settingsBadge') || 'CONFIG';
    this.render();
  }

  public open(): void {
    this.syncTheme();
    this.cb.bridge.refreshMidiDevices();
    this.render();
    this.shell.open();
  }

  public toggle(): void {
    this.shell.toggle();
  }

  public syncTheme(): void {
    const theme = document.documentElement.getAttribute('data-theme');
    if (theme) this.shell.dialog.setAttribute('data-theme', theme);
  }

  private render(): void {
    const sr = Math.round(this.cb.bridge.getSampleRate());
    this.shell.body.innerHTML = buildSettingsModalHtml(
      this.state, sr, this.cb.bridge.isNative, this.globalTranspose, this.scaleRoot, this.scaleType, this.midiDevices,
    );

    const commit = () => {
      this.cb.bridge.updateSystemSettings(this.state);
      this.cb.onSettingsApplied(this.getState());
    };

    const dirInput = this.shell.body.querySelector('#set-workdir') as HTMLInputElement | null;
    dirInput?.addEventListener('change', () => { this.state.workingDirectory = dirInput.value.trim(); commit(); });
    this.shell.body.querySelector('#btn-browse-dir')?.addEventListener('click', () => this.cb.bridge.chooseWorkingDir());

    const polyIn = this.shell.body.querySelector('#set-poly') as HTMLInputElement | null;
    polyIn?.addEventListener('input', () => {
      this.state.maxPolyphony = parseInt(polyIn.value, 10);
      const lbl = this.shell.body.querySelector('#val-poly');
      if (lbl) lbl.textContent = String(this.state.maxPolyphony);
      commit();
    });

    const tuneIn = this.shell.body.querySelector('#set-tune') as HTMLInputElement | null;
    const applyTune = (hz: number) => {
      this.state.masterTuneHz = hz;
      if (tuneIn) tuneIn.value = String(hz);
      const lbl = this.shell.body.querySelector('#val-tune');
      if (lbl) lbl.textContent = `${hz.toFixed(1)} Hz`;
      commit();
    };
    tuneIn?.addEventListener('input', () => applyTune(parseFloat(tuneIn.value)));
    this.shell.body.querySelector('#btn-tune-440')?.addEventListener('click', () => applyTune(440.0));

    const bpmIn = this.shell.body.querySelector('#set-bpm') as HTMLInputElement | null;
    bpmIn?.addEventListener('input', () => {
      this.state.standaloneBpm = parseFloat(bpmIn.value);
      const lbl = this.shell.body.querySelector('#val-bpm');
      if (lbl) lbl.textContent = String(Math.round(this.state.standaloneBpm));
      commit();
    });

    const transIn = this.shell.body.querySelector('#set-trans') as HTMLInputElement | null;
    transIn?.addEventListener('input', () => {
      this.globalTranspose = parseInt(transIn.value, 10);
      const lbl = this.shell.body.querySelector('#val-trans');
      if (lbl) lbl.textContent = `${this.globalTranspose > 0 ? '+' : ''}${this.globalTranspose} st`;
      this.cb.bridge.setParam(0, 'globalTranspose', this.globalTranspose);
      this.cb.onGlobalTransposeChange?.(this.globalTranspose);
    });
    const scaleRoot = this.shell.body.querySelector('#set-scale-root') as HTMLSelectElement | null;
    scaleRoot?.addEventListener('change', () => {
      this.scaleRoot = parseInt(scaleRoot.value, 10);
      this.cb.bridge.setParam(0, 'globalScaleRoot', this.scaleRoot);
      this.cb.onScaleChange?.(this.scaleRoot, this.scaleType);
    });
    const scaleType = this.shell.body.querySelector('#set-scale-type') as HTMLSelectElement | null;
    scaleType?.addEventListener('change', () => {
      this.scaleType = parseInt(scaleType.value, 10);
      this.cb.bridge.setParam(0, 'globalScale', this.scaleType);
      this.cb.bridge.setParam(0, 'globalScaleQuantize', this.scaleType > 0 ? 1 : 0);
      this.cb.onScaleChange?.(this.scaleRoot, this.scaleType);
    });

    this.shell.body.querySelector('#btn-refresh-midi')?.addEventListener('click', () => {
      this.cb.bridge.refreshMidiDevices();
    });
    this.shell.body.querySelectorAll<HTMLInputElement>('input[data-midi-dir]').forEach((inp) => {
      inp.addEventListener('change', () => {
        const dir = inp.dataset.midiDir === 'output' ? 'output' : 'input';
        const id = inp.dataset.midiId ?? '';
        if (id) this.cb.bridge.setMidiDeviceEnabled(dir, id, inp.checked);
      });
    });
  }
}
