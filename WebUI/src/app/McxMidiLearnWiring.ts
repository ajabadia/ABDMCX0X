/**
 * ABDMCX0X -- McxMidiLearnWiring.ts
 * Integrates @abdsynths/shared MIDI Learn N:M Store, Context Menu & Matrix Drawer with WebMIDI + Engine.
 * Strict line limit: < 180 lines. 100% tokenized.
 */

import {
  MIDI_SOURCE_TYPES, attachMidiLearnUI, createMidiLearnDrawerContent, createMidiLearnStore,
} from '@abdsynths/shared/components/midiLearn.js';
import { attachDialogDrag, bringToFront } from '@abdsynths/shared/diagnostic-probe';
import type { McxHostBridge, McxMidiDevicesDto, McxParamKey } from '../bridge/McxHostBridge';
import { webMidiService } from '../midi/McxWebMidiService';
import type { McxAppState } from './McxAppState';
import { createMidiLearnAutoDetector } from './McxMidiLearnAutoDetect';

interface LearnParamDef { index: number; key: string; name: string; group: string; min: number; max: number; }

const PERF_LEARN_PARAMS: LearnParamDef[] = [
  ...Array.from({ length: 10 }, (_, i) => ({ index: 910 + i, key: `perf.macro.${i + 1}`, name: `Perf Macro ${i + 1}`, group: 'Performance', min: 0, max: 1 })),
  { index: 920, key: 'perf.xy.x', name: 'Perf XY Pad X', group: 'Performance', min: 0, max: 1 }, { index: 921, key: 'perf.xy.y', name: 'Perf XY Pad Y', group: 'Performance', min: 0, max: 1 },
];

const LEARNABLE_PARAMS: LearnParamDef[] = [
  { index: 6, key: 'partLevel', name: 'Part Level', group: 'Mixer', min: 0, max: 1 },
  { index: 7, key: 'partPan', name: 'Part Pan', group: 'Mixer', min: -1, max: 1 },
  { index: 8, key: 'reverbSend', name: 'Send A (Reverb)', group: 'Mixer', min: 0, max: 1 },
  { index: 9, key: 'chorusSend', name: 'Send B (Chorus)', group: 'Mixer', min: 0, max: 1 },
  { index: 47, key: 'delaySend', name: 'Send C (Delay)', group: 'Mixer', min: 0, max: 1 },
  { index: 48, key: 'auxSend', name: 'Send D (Aux)', group: 'Mixer', min: 0, max: 1 },
  { index: 0, key: 'filterCutoff', name: 'Filter Cutoff', group: 'Filter', min: 0, max: 1 },
  { index: 1, key: 'filterResonance', name: 'Filter Resonance', group: 'Filter', min: 0, max: 1 },
  { index: 2, key: 'ampAttack', name: 'Amp Attack', group: 'Envelope', min: 0, max: 1 },
  { index: 3, key: 'ampDecay', name: 'Amp Decay', group: 'Envelope', min: 0, max: 1 },
  { index: 4, key: 'ampSustain', name: 'Amp Sustain', group: 'Envelope', min: 0, max: 1 },
  { index: 5, key: 'ampRelease', name: 'Amp Release', group: 'Envelope', min: 0, max: 1 },
  { index: 46, key: 'driveAmount', name: 'Drive Amount', group: 'Channel FX', min: 0, max: 1 },
  { index: 38, key: 'eqLowGain', name: 'EQ Low Gain', group: 'Channel FX', min: -12, max: 12 },
  { index: 40, key: 'eqMidGain', name: 'EQ Mid Gain', group: 'Channel FX', min: -12, max: 12 },
  { index: 43, key: 'eqHighGain', name: 'EQ High Gain', group: 'Channel FX', min: -12, max: 12 },
  { index: 71, key: 'lfo1Rate', name: 'LFO 1 Rate', group: 'LFO', min: 0, max: 1 },
  { index: 73, key: 'lfo1Depth', name: 'LFO 1 Depth', group: 'LFO', min: 0, max: 1 },
  { index: 78, key: 'lfo2Rate', name: 'LFO 2 Rate', group: 'LFO', min: 0, max: 1 },
  { index: 80, key: 'lfo2Depth', name: 'LFO 2 Depth', group: 'LFO', min: 0, max: 1 },
  { index: 900, key: 'masterVolume', name: 'Master Volume', group: 'Master', min: 0, max: 1 },
  ...PERF_LEARN_PARAMS,
];

export function mountMidiLearnWiring(bridge: McxHostBridge, state: McxAppState) {
  let dialogEl: HTMLDialogElement | null = null;
  const nrpnState = new Map<string, { msb: number; lsb: number }>();
  const byIdx = new Map(LEARNABLE_PARAMS.map((p) => [p.index, p]));
  const byKey = new Map<string, LearnParamDef>(LEARNABLE_PARAMS.map((p) => [p.key, p]));

  const store = createMidiLearnStore({
    storageKey: 'abdmcx0x.midiLearn.v1',
    persist: true,
    onApplyParam: (targetIndex: number, targetKey: string, normValue: number) => {
      if (targetIndex === 900 || targetKey === 'masterVolume') {
        bridge.setMasterVolume(normValue);
        state.refs.masterPanel?.setVolume(normValue);
        return;
      }
      if (targetKey?.startsWith('perf.')) {
        state.refs.performanceModal?.applyExternalMidiTarget(targetKey, normValue);
        return;
      }
      const p = byIdx.get(targetIndex) || byKey.get(targetKey);
      if (!p || p.key === 'masterVolume') return;
      const val = p.min + normValue * (p.max - p.min);
      const partIdx = state.focusedPart;
      if (state.partsState[partIdx]) (state.partsState[partIdx] as any)[p.key] = val;
      bridge.setParam(partIdx, p.key as McxParamKey, val);
      state.refs.toneDrawer?.updateParamLive?.(p.key as McxParamKey, val);
    },
  });

  const detector = createMidiLearnAutoDetector({
    store,
    bridge,
    onApplied: (prof, reason) => {
      state.setLcdLine2(`MIDI LEARN: ${prof.displayName} (${reason})`);
      if (dialogEl?.open) openDrawer(-1);
    },
    onCatalogChanged: () => { if (dialogEl?.open) openDrawer(-1); },
  });
  bridge.onMidiLearnProfiles((json) => detector.setCatalogJson(json));
  bridge.onMidiLearnAutoDetect((ev) => detector.handleNativeAutoDetect(ev));

  const renderProfileBar = (host: HTMLElement) => {
    const bar = document.createElement('div'); bar.className = 'mcx-ml-profile-bar';
    const profiles = detector.getProfiles();
    const optsHtml = profiles.length > 0
      ? profiles.map((p) => `<option value="${p.device}"${p.device === detector.getLastAppliedDevice() ? ' selected' : ''}>${p.displayName} (${p.mappingCount})</option>`).join('')
      : '<option value="">Sin perfiles guardados</option>';
    bar.innerHTML = `<span class="mcx-ml-profile-lbl">PERFIL</span><select class="mcx-ml-profile-sel" aria-label="Perfil de hardware MIDI">${optsHtml}</select><button type="button" class="mcx-ml-profile-btn" data-act="ml-load">Cargar</button><label class="mcx-ml-auto-chk"><input type="checkbox" data-act="ml-auto"${detector.isAutoEnabled() ? ' checked' : ''} />Auto</label><button type="button" class="mcx-ml-profile-btn" data-act="ml-rescan">Reescanear</button>`;
    const sel = bar.querySelector<HTMLSelectElement>('.mcx-ml-profile-sel');
    bar.querySelector('[data-act="ml-load"]')?.addEventListener('click', () => { if (sel?.value) detector.applyByDeviceId(sel.value); });
    bar.querySelector<HTMLInputElement>('[data-act="ml-auto"]')?.addEventListener('change', (e) => detector.setAutoEnabled((e.target as HTMLInputElement).checked));
    bar.querySelector('[data-act="ml-rescan"]')?.addEventListener('click', () => { void detector.refreshProfiles(); });
    host.appendChild(bar);
  };

  const closeDrawer = () => {
    if (dialogEl) {
      if (typeof dialogEl.close === 'function' && dialogEl.open) {
        try { dialogEl.close(); } catch { dialogEl.removeAttribute('open'); }
      }
      dialogEl.removeAttribute('open');
    }
  };
  const toggleDrawer = (focusParamIndex = -1) => {
    if (dialogEl?.hasAttribute('open') || dialogEl?.open) closeDrawer(); else openDrawer(focusParamIndex);
  };

  const openDrawer = (focusParamIndex = -1) => {
    if (!dialogEl) {
      dialogEl = document.createElement('dialog');
      dialogEl.className = 'mcx-midilearn-dialog';
      dialogEl.setAttribute('aria-label', 'MIDI Learn Matrix');
      dialogEl.addEventListener('keydown', (ev) => { if (ev.key === 'Escape') { ev.preventDefault(); closeDrawer(); } });
      dialogEl.addEventListener('cancel', (ev) => { ev.preventDefault(); closeDrawer(); });
      dialogEl.addEventListener('click', (ev) => {
        if ((ev.target as HTMLElement).closest('.mcx-modal-close-btn, [data-act="close"], #btn-ml-close')) {
          ev.preventDefault(); ev.stopPropagation(); closeDrawer();
        }
      });
      document.body.appendChild(dialogEl);
    }
    dialogEl.innerHTML = '';
    const head = document.createElement('div');
    head.className = 'mcx-midilearn-head'; head.setAttribute('data-drag-handle', '');
    head.innerHTML = '<div class="mcx-midilearn-title-wrap"><span class="mcx-midilearn-badge">MIDI LEARN</span><h2 class="mcx-midilearn-title">MATRIZ MIDI LEARN &amp; CC / NRPN</h2><span class="mcx-midilearn-sub">Mapeo N:M &amp; Auto-Detección</span></div>'
      + '<div class="mcx-midilearn-actions">'
      + '<button type="button" class="btn btn-xs btn-outline" id="mcx-ml-btn-badges" title="Mostrar insignias en panel">Insignias</button>'
      + '<button type="button" class="btn btn-xs btn-outline" id="mcx-ml-btn-imp" title="Importar mapa JSON">Importar</button>'
      + '<button type="button" class="btn btn-xs btn-outline" id="mcx-ml-btn-exp" title="Exportar mapa JSON">Exportar</button>'
      + '<button type="button" class="btn btn-xs btn-outline btn-danger" id="mcx-ml-btn-clr" title="Limpiar todas las asignaciones">Limpiar</button>'
      + '<button type="button" class="mcx-modal-close-btn" data-act="close" aria-label="Cerrar (Esc)"><svg viewBox="0 0 24 24" width="14" height="14" stroke="currentColor" stroke-width="2.5" fill="none"><line x1="18" y1="6" x2="6" y2="18"/><line x1="6" y1="6" x2="18" y2="18"/></svg></button>'
      + '</div>';
    attachDialogDrag(dialogEl, head);
    dialogEl.appendChild(head);

    const body = document.createElement('div');
    body.className = 'mcx-midilearn-body';
    if (detector.getProfiles().length === 0) void detector.refreshProfiles();
    renderProfileBar(body);
    const content = createMidiLearnDrawerContent({
      store, parameters: LEARNABLE_PARAMS, focusParamIndex, synthName: 'ABDMCX0X', onClose: closeDrawer, locale: 'es',
    });
    content.querySelector('.drawer-header')?.remove();
    body.appendChild(content);
    dialogEl.appendChild(body);

    const closeBtn = head.querySelector<HTMLButtonElement>('.mcx-modal-close-btn');
    if (closeBtn) {
      closeBtn.onclick = (e) => { e.preventDefault(); e.stopPropagation(); closeDrawer(); };
    }
    head.querySelector('#mcx-ml-btn-badges')?.addEventListener('click', () => content.querySelector<HTMLButtonElement>('#btn-ml-overlay-toggle')?.click());
    head.querySelector('#mcx-ml-btn-imp')?.addEventListener('click', () => content.querySelector<HTMLButtonElement>('#btn-ml-import')?.click());
    head.querySelector('#mcx-ml-btn-exp')?.addEventListener('click', () => content.querySelector<HTMLButtonElement>('#btn-ml-export')?.click());
    head.querySelector('#mcx-ml-btn-clr')?.addEventListener('click', () => content.querySelector<HTMLButtonElement>('#btn-ml-clear-all')?.click());

    if (!dialogEl.open) { if (typeof dialogEl.show === 'function') dialogEl.show(); else dialogEl.setAttribute('open', ''); }
    bringToFront(dialogEl);
  };

  const ui = attachMidiLearnUI({
    store, root: document.body,
    getParamMeta: (idx: number) => {
      const p = byIdx.get(Number(idx));
      return p ? { name: p.name, group: p.group, key: p.key, min: p.min, max: p.max } : { name: `Param #${idx}`, group: 'Part', key: `param_${idx}`, min: 0, max: 1 };
    },
    onOpenDrawer: (focusIdx?: number) => openDrawer(focusIdx ?? -1),
  });

  const unsubMidi = webMidiService.onMidiInput((port, bytes) => {
    if (!bytes || bytes.length < 2) return;
    if (bytes[0] === 0xF0) { detector.handleSysEx(bytes); return; }
    const status = bytes[0] ?? 0, hi = status & 0xF0, ch = (status & 0x0F) + 1;
    const d1 = (bytes[1] ?? 0) & 0x7F, d2 = (bytes[2] ?? 0) & 0x7F;
    if (hi === 0xB0 && bytes.length >= 3) {
      const nKey = `${port}:${ch}`, nrpn = nrpnState.get(nKey) ?? { msb: -1, lsb: -1 };
      if (d1 === 99) { nrpn.msb = d2; nrpnState.set(nKey, nrpn); return; }
      if (d1 === 98) { nrpn.lsb = d2; nrpnState.set(nKey, nrpn); return; }
      if (d1 === 6 && nrpn.msb >= 0 && nrpn.lsb >= 0) {
        store.handleIncomingMidi({ sourceType: MIDI_SOURCE_TYPES.NRPN, channel: ch, number: (nrpn.msb << 7) | nrpn.lsb, rawValue: d2 });
        return;
      }
      store.handleIncomingMidi({ sourceType: MIDI_SOURCE_TYPES.CC, channel: ch, number: d1, rawValue: d2 });
    } else if (hi === 0xD0) {
      store.handleIncomingMidi({ sourceType: MIDI_SOURCE_TYPES.AFTERTOUCH, channel: ch, number: 0, rawValue: d1 });
    } else if (hi === 0xE0 && bytes.length >= 3) {
      const pb = (d2 << 7) | d1;
      store.handleIncomingMidi({ sourceType: MIDI_SOURCE_TYPES.PITCH_BEND, channel: ch, number: 0, rawValue: pb, normalizedValue: pb / 16383 });
    }
  });

  if (!bridge.isNative) void detector.refreshProfiles();
  state.refs.onOpenMidiLearn = () => toggleDrawer(-1);
  return {
    store, detector, openDrawer, closeDrawer, toggleDrawer,
    onMidiDevices: (dto: McxMidiDevicesDto) => detector.handleMidiDevices(dto),
    refreshUi: () => ui.refresh(),
    destroy: () => { unsubMidi(); ui.destroy(); dialogEl?.remove(); },
  };
}
