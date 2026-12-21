/**
 * ABDMCX0X -- McxMidiFxWiring.ts
 * Multi-part 6-module MIDI FX chain & modal wiring.
 * Forwards Chase Play parameters directly to La50SoundEngine when part uses la50_synth.
 * Strictly < 150 lines.
 */

import { MidiFaceplateModal, MidiMonitorModal, createStandaloneMidiFxChain } from '@abdsynths/shared/components';
import type { McxHostBridge } from '../bridge/McxHostBridge';
import type { McxAppState } from './McxAppState';
import { getLocale } from '../i18n/mcxI18n';

export function isLa50Part(state: McxAppState, partIdx: number): boolean {
  const ps = state.partsState[partIdx];
  if (!ps || (ps.routeMode ?? 0) === 1 || ps.engineTypeIndex === 1) return false;
  if (ps.engineTypeId === 'la50_synth') return true;
  return state.refs.synthModal?.getPartBridge?.(partIdx)?.getDescriptor?.().typeId === 'la50_synth';
}

export function mountMidiFxWiring(bridge: McxHostBridge, state: McxAppState) {
  let monitor: MidiMonitorModal | null = null;
  const ensureMonitor = () => {
    if (!monitor) {
      monitor = new MidiMonitorModal({ id: 'mcx-midi-monitor', title: 'ABDMCX0X — MIDI Monitor', locale: getLocale() === 'en' ? 'en' : 'es' });
    }
    return monitor;
  };
  const chain = createStandaloneMidiFxChain({
    partCount: 64,
    bpm: state.globalSettings?.standaloneBpm || 120,
    emitNoteOn: (partIdx, note, vel) => { monitor?.logNoteOn(note, vel, { ch: (partIdx % 16) + 1, dir: 'int', source: `P${partIdx + 1}` }); bridge.noteOn(partIdx, note, vel); },
    emitNoteOff: (partIdx, note) => { monitor?.logNoteOff(note, { ch: (partIdx % 16) + 1, dir: 'int', source: `P${partIdx + 1}` }); bridge.noteOff(partIdx, note); },
    isNativeChasePart: (partIdx) => isLa50Part(state, partIdx),
    onForwardChaseParam: (partIdx, key, val) => {
      const num = Number(val);
      if (state.refs.synthModal?.getPartBridge) {
        state.refs.synthModal.getPartBridge(partIdx).setParam(key, num);
      } else {
        bridge.setEngineParam(partIdx, key, num);
      }
    },
    getForwardedChaseParam: (partIdx, key) => {
      const pb = state.refs.synthModal?.getPartBridge?.(partIdx);
      return pb ? pb.getParam(key) : undefined;
    },
    onParamChange: (partIdx, key, val) => {
      state.setLcdLine2(`P${String(partIdx + 1).padStart(2, '0')} MIDI FX ${key}: ${val}`);
    },
  });

  const modalBridge = chain.createModalBridge(state.focusedPart ?? 0);
  const modal = new MidiFaceplateModal({
    partIndex: state.focusedPart ?? 0,
    partCount: 16,
    mode: 'fx_rack',
    algoId: 'chase',
    locale: getLocale() === 'en' ? 'en' : 'es',
    bridge: modalBridge,
  });

  const handle = {
    chain,
    modal,
    open: (partIdx = state.focusedPart) => {
      modalBridge.setPartIndex?.(partIdx);
      modal.open(partIdx, undefined, modalBridge);
    },
    toggle: (partIdx = state.focusedPart) => {
      modalBridge.setPartIndex?.(partIdx);
      modal.toggle(partIdx, undefined, modalBridge);
    },
    toggleMonitor: () => ensureMonitor().toggle(),
    syncPart: (partIdx: number) => {
      if (!modal.isOpen()) return;
      modalBridge.setPartIndex?.(partIdx);
      modal.sync();
    },
    onPartEngineState: (partIdx: number) => {
      if (modal.isOpen() && modalBridge.getPartIndex?.() === partIdx) modal.sync();
    },
    noteOn: (partIdx: number, note: number, vel = 0.85) => chain.noteOn(partIdx, note, vel),
    noteOff: (partIdx: number, note: number) => chain.noteOff(partIdx, note),
    setBpm: (bpm: number) => chain.setBpm(bpm),
    setLocale: (loc: 'en' | 'es') => {
      (modal as any).options.locale = loc;
      monitor?.setLocale(loc);
      if (modal.isOpen()) modal.open(modalBridge.getPartIndex?.() ?? state.focusedPart, undefined, modalBridge);
    },
    destroy: () => {
      monitor?.destroy();
      modal.destroy();
      chain.destroy();
    },
  };
  state.refs.midiFx = handle;
  return handle;
}
