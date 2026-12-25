/**
 * ABDMCX0X -- McxInstrumentRouteModalEvents.ts
 * Event binding helper for McxInstrumentRouteModal.
 */

import { ensureEngineWaveDependencies } from '../app/McxSoundBankManager';
import type { McxEngineDescriptorDto, McxHostBridge, McxMidiDevicesDto } from '../bridge/McxHostBridge';
import { bindHardwareRouteControls } from '../midi/McxHardwareRouteBinding';
import type { EngineBrowserState } from './McxEngineBrowserHelper';
import { bindRouteBrowserControls } from './McxInstrumentRouteModalView';
import type { McxPartUiState } from './McxMixerConsole';

export interface RouteModalEventContext {
  body: HTMLElement;
  part: number;
  partState: McxPartUiState;
  bridge: McxHostBridge;
  catalog: McxEngineDescriptorDto[];
  browserState: EngineBrowserState;
  getDevices: () => McxMidiDevicesDto;
  getPartState: (idx: number) => McxPartUiState;
  onPartUpdated: (idx: number) => void;
  onOpenToneDrawer: (idx: number) => void;
  setLcdLine2: (text: string) => void;
  close: () => void;
  render: () => void;
}

export function bindRouteModalEvents(ctx: RouteModalEventContext): void {
  const { body, part: p, partState: ps, bridge: b, catalog, browserState } = ctx;
  const tag = `P${String(p + 1).padStart(2, '0')}`;

  body.querySelectorAll<HTMLElement>('[data-act="close"]').forEach((el) => el.addEventListener('click', () => ctx.close()));
  body.querySelectorAll<HTMLButtonElement>('[data-kind]').forEach((btn) => {
    btn.addEventListener('click', () => {
      const next = btn.dataset.kind === 'drum_map' ? 'drum_map' : 'chromatic';
      ps.kind = next; b.setParam(p, 'partKind', next === 'drum_map' ? 1 : 0);
      b.requestPartEngineState(p);
      ctx.setLcdLine2(`${tag} FORMAT: ${next === 'drum_map' ? 'DRUM' : 'CHROMATIC'}`);
      ctx.onPartUpdated(p); ctx.render();
    });
  });

  body.querySelectorAll<HTMLButtonElement>('[data-route]').forEach((btn) => {
    btn.addEventListener('click', () => {
      const mode = parseInt(btn.dataset.route ?? '0', 10);
      ps.routeMode = mode; b.setParam(p, 'routeMode', mode);
      if (mode === 1) {
        ps.engineTypeIndex = 1; ps.engineTypeId = 'external_midi';
        ps.name = 'External MIDI'; ps.coverUrl = undefined; ps.soundBankId = undefined; ps.soundBankName = undefined; ps.factoryPresetIndex = undefined;
        b.selectPartEngineType(p, 1);
      } else if (ps.engineTypeIndex === 1 || ps.engineTypeId === 'external_midi') {
        ps.engineTypeIndex = 0; ps.engineTypeId = 'structured_rompler';
        ps.name = ''; ps.coverUrl = undefined; ps.soundBankId = undefined; ps.soundBankName = undefined; ps.factoryPresetIndex = undefined;
        b.selectPartEngineType(p, 0); b.requestPartEngineState(p);
      }
      b.requestPartPresets(p);
      ctx.setLcdLine2(`${tag} DESTINO: ${mode === 1 ? 'EXT MIDI' : mode === 2 ? 'A+B LAYER' : 'INTERNAL'}`);
      ctx.onPartUpdated(p); ctx.render();
    });
  });

  const selectEngine = (idx: number): void => {
    const desc = catalog.find((e) => e.index === idx);
    ps.engineTypeIndex = idx; ps.engineTypeId = desc?.typeId || ps.engineTypeId;
    ps.name = ''; ps.coverUrl = undefined; ps.soundBankId = undefined; ps.soundBankName = undefined; ps.factoryPresetIndex = 0;
    b.selectPartEngineType(p, idx, desc?.typeId); ensureEngineWaveDependencies(desc?.typeId, b);
    if (desc?.supportsDrumMode === false) { ps.kind = 'chromatic'; b.setParam(p, 'partKind', 0); }
    else if (desc?.supportsChromaticMode === false) { ps.kind = 'drum_map'; b.setParam(p, 'partKind', 1); }
    b.requestPartPresets(p); b.requestPartEngineState(p);
    ctx.setLcdLine2(`${tag} MOTOR: ${desc?.displayName ?? idx}`);
    ctx.onPartUpdated(p); ctx.render();
  };

  bindRouteBrowserControls(body, browserState, () => ctx.render());
  body.querySelectorAll<HTMLButtonElement>('[data-engine-idx]').forEach((btn) => btn.addEventListener('click', () => {
    const idx = parseInt(btn.dataset.engineIdx ?? '', 10); if (!Number.isNaN(idx)) selectEngine(idx);
  }));
  body.querySelector<HTMLSelectElement>('#mcx-route-engine')?.addEventListener('change', (ev) => {
    selectEngine(parseInt((ev.target as HTMLSelectElement).value, 10));
  });
  body.querySelector<HTMLSelectElement>('#mcx-route-in-port')?.addEventListener('change', (ev) => {
    const portIdx = parseInt((ev.target as HTMLSelectElement).value, 10);
    const dev = portIdx > 0 ? ctx.getDevices().inputs.find((d) => d.portIndex === portIdx) : undefined;
    ps.midiInPortIndex = portIdx; ps.midiInDeviceName = dev?.name ?? '';
    if (dev && !dev.enabled && b.isNative) b.setMidiDeviceEnabled('input', dev.id, true);
    b.setPartMidiDevice(p, 'input', portIdx, dev?.name ?? '');
    ctx.setLcdLine2(`${tag} MIDI IN: ${dev ? dev.name : portIdx === 0 ? 'DAW' : 'SEQ'}`); ctx.onPartUpdated(p); ctx.render();
  });
  body.querySelector<HTMLSelectElement>('#mcx-route-port')?.addEventListener('change', (ev) => {
    const portIdx = parseInt((ev.target as HTMLSelectElement).value, 10);
    const dev = portIdx > 0 ? ctx.getDevices().outputs.find((d) => d.portIndex === portIdx) : undefined;
    ps.midiPortIndex = portIdx; ps.midiOutDeviceName = dev?.name ?? '';
    if (dev && !dev.enabled && b.isNative) b.setMidiDeviceEnabled('output', dev.id, true);
    b.setPartMidiDevice(p, 'output', portIdx, dev?.name ?? '');
    ctx.setLcdLine2(`${tag} MIDI OUT: ${dev ? dev.name : 'DAW'}`);
    ctx.onPartUpdated(p); ctx.render();
  });
  body.querySelector('[data-act="refresh-midi"]')?.addEventListener('click', () => b.refreshMidiDevices());
  body.querySelector<HTMLSelectElement>('#mcx-route-ch')?.addEventListener('change', (ev) => {
    const ch = parseInt((ev.target as HTMLSelectElement).value, 10);
    ps.midiChannel = ch; b.setParam(p, 'partMidiChannel', ch);
    ctx.setLcdLine2(`${tag} MIDI CH ${ch}`); ctx.onPartUpdated(p); ctx.render();
  });
  body.querySelector('[data-act="toggle-tr"]')?.addEventListener('click', () => {
    const next = ps.followTranspose === false; ps.followTranspose = next; b.setParam(p, 'partFollowTranspose', next ? 1 : 0); ctx.render();
  });
  body.querySelector('[data-act="audition"]')?.addEventListener('click', () => {
    void b.enableAudio(); const note = ps.kind === 'drum_map' ? 36 : 60;
    b.noteOn(p, note, 0.85); setTimeout(() => b.noteOff(p, note), 280);
  });
  body.querySelectorAll<HTMLElement>('[data-act="open-tone"]').forEach((el) => el.addEventListener('click', () => {
    ctx.close(); ctx.onOpenToneDrawer(p);
  }));
  bindHardwareRouteControls({ bridge: b, part: p, root: body, getPartState: ctx.getPartState, onPartUpdated: ctx.onPartUpdated, setLcdLine2: ctx.setLcdLine2, render: () => ctx.render() });
}
