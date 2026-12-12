/**
 * ABDMCX0X -- McxToneDrawerFxPicker.ts
 * Connects Aux Sends (A..D) and Direct Track Insert with Active Rack Bays only.
 * Strictly < 200 lines.
 */

import { findAlgorithmById } from '@abdsynths/shared/components';
import { t } from '../i18n/mcxI18n';
import type { McxHostBridge } from '../bridge/McxHostBridge';
import type { McxPartUiState } from './McxMixerConsole';

export interface McxDrawerFxPickerOptions {
  bridge: McxHostBridge; getPartIdx: () => number; getPartState: (idx: number) => McxPartUiState;
  getRackSlots?: () => any[]; getSendTargets?: () => number[]; knobsMgr?: any;
  onSetSendTarget?: (bus: number, bay: number) => void;
  onPartUpdated?: (idx: number, ps: McxPartUiState) => void; setLcdLine2?: (text: string) => void;
}

function resolveSlotCover(slot: any): string {
  if (!slot || slot.engine === 0) return '';
  if (slot.image) return slot.image;
  return findAlgorithmById(slot.algoId)?.image || '';
}

const SEND_KEYS = ['reverbSend', 'chorusSend', 'delaySend', 'auxSend'] as const;

export function syncLockPartFxButton(el: HTMLElement, locked: boolean): void {
  const btn = el.querySelector<HTMLButtonElement>('#mcx-btn-lock-part-fx');
  if (!btn) return;
  const on = Boolean(locked);
  btn.classList.toggle('is-active', on); btn.setAttribute('aria-pressed', on ? 'true' : 'false');
}

export function syncInsertButtonUi(el: HTMLElement, curSlot: number, rackSlots?: any[]): void {
  const btn = el.querySelector<HTMLButtonElement>('#mcx-btn-track-insert');
  const badgeEl = el.querySelector<HTMLElement>('#mcx-insert-badge');
  const nameEl = el.querySelector<HTMLElement>('#mcx-insert-name');
  const clearBtn = el.querySelector<HTMLButtonElement>('#mcx-btn-clear-insert');
  const img = el.querySelector<HTMLImageElement>('#mcx-insert-thumb');
  const fallback = el.querySelector<HTMLElement>('#mcx-insert-fallback');
  const slot = curSlot >= 0 ? rackSlots?.[curSlot] : null;
  const hasInsert = Boolean(slot && slot.engine !== 0);
  if (clearBtn) clearBtn.hidden = !hasInsert;
  if (!btn || !nameEl || !badgeEl) return;

  const activeSlots = (rackSlots || []).filter((s: any) => s && s.engine !== 0);
  const rackHasAny = activeSlots.length > 0;
  btn.disabled = !rackHasAny;
  btn.classList.toggle('is-rack-empty', !rackHasAny);
  btn.classList.toggle('has-insert', hasInsert); btn.classList.toggle('is-empty', !hasInsert);

  if (!rackHasAny) {
    badgeEl.textContent = 'OFF'; nameEl.textContent = 'Rack vacío (carga FX primero)';
    if (img) img.style.display = 'none';
    if (fallback) { fallback.style.display = 'inline'; fallback.textContent = 'OFF'; }
    btn.title = 'No hay efectos en el rack. Carga efectos en el rack para poder insertar.'; return;
  }
  if (!hasInsert) {
    badgeEl.textContent = 'INS'; nameEl.textContent = '+ ELEGIR INSERTO';
    if (img) img.style.display = 'none';
    if (fallback) { fallback.style.display = 'inline'; fallback.textContent = '+'; }
    btn.title = 'Clic para elegir efecto de inserción entre los activos del Rack'; return;
  }
  const name = slot.name || slot.algoId || `Bahía ${curSlot + 1}`, cover = resolveSlotCover(slot);
  badgeEl.textContent = `B${curSlot + 1}`; nameEl.textContent = name;
  if (img && cover) { img.src = cover; img.style.display = 'block'; if (fallback) fallback.style.display = 'none'; }
  else { if (img) img.style.display = 'none'; if (fallback) { fallback.style.display = 'inline'; fallback.textContent = `B${curSlot + 1}`; } }
  btn.title = `Inserto: ${name} (Bahía ${curSlot + 1}). Clic para cambiar`;
}

export function syncSendTargetButtons(el: HTMLElement, sendTargets?: number[], rackSlots?: any[], knobsMgr?: any): void {
  const tgts = sendTargets ?? [0, 1, 2, 3];
  el.querySelectorAll<HTMLElement>('[data-send-target]').forEach((card) => {
    const bus = parseInt(card.dataset.sendTarget ?? '-1', 10);
    if (bus < 0 || bus >= tgts.length) return;
    const slotIdx = tgts[bus], slot = slotIdx >= 0 ? rackSlots?.[slotIdx] : null;
    const hasEffect = Boolean(slot && slot.engine !== 0);
    const nameEl = card.querySelector<HTMLElement>('[data-send-name]');
    const img = card.querySelector<HTMLImageElement>('[data-send-thumb]');
    const fallback = card.querySelector<HTMLElement>('[data-send-fallback]');
    const param = SEND_KEYS[bus];

    knobsMgr?.setParamDisabled(param, !hasEffect);
    const cell = card.closest('.mcx-send-knob-cell');
    if (cell) {
      cell.classList.toggle('is-send-inactive', !hasEffect);
      const preBtn = cell.querySelector<HTMLButtonElement>('[data-send-pre]');
      const muteBtn = cell.querySelector<HTMLButtonElement>('[data-ch-mute], [data-send-mute]');
      if (preBtn) { preBtn.disabled = !hasEffect; preBtn.classList.toggle('is-disabled', !hasEffect); }
      if (muteBtn) { muteBtn.disabled = !hasEffect; muteBtn.classList.toggle('is-disabled', !hasEffect); }
    }

    card.classList.toggle('is-empty', !hasEffect);
    if (!hasEffect) {
      if (nameEl) nameEl.textContent = slotIdx >= 0 ? `+ B${slotIdx + 1}: ELEGIR FX` : '+ ASIGNAR FX';
      if (img) img.style.display = 'none';
      if (fallback) { fallback.style.display = 'inline'; fallback.textContent = '+'; }
      card.title = `Envío ${bus + 1} (${String.fromCharCode(65 + bus)}): Clic para asignar o cargar efecto en el Rack`;
    } else {
      const name = slot.name || slot.algoId || `Bahía ${slotIdx + 1}`, cover = resolveSlotCover(slot);
      if (nameEl) nameEl.textContent = name;
      if (img && cover) { img.src = cover; img.style.display = 'block'; if (fallback) fallback.style.display = 'none'; }
      else { if (img) img.style.display = 'none'; if (fallback) { fallback.style.display = 'inline'; fallback.textContent = `B${slotIdx + 1}`; } }
      card.title = `Envío ${bus + 1} (${String.fromCharCode(65 + bus)}) → ${name} (Bahía ${slotIdx + 1}). Clic para cambiar`;
    }
  });
}

let _activeSlotPop: HTMLElement | null = null;
function closeSlotPopover() { if (_activeSlotPop) { _activeSlotPop.remove(); _activeSlotPop = null; } }

function openRackSlotPickerPopover({ anchorEl, title, curSlot, rackSlots, onSelect }: {
  anchorEl: HTMLElement; title: string; curSlot: number; rackSlots: any[]; onSelect: (slot: number) => void;
}) {
  closeSlotPopover();
  const activeSlots = (rackSlots || []).filter((s: any) => s && s.engine !== 0);
  const pop = document.createElement('div');
  pop.className = 'mcx-rack-slot-popover';
  const headHtml = `<div class="mcx-rack-slot-popover-head"><span>${title}</span><button type="button" class="mcx-insert-clear-btn" aria-label="Cerrar">&times;</button></div>`;
  if (activeSlots.length === 0) {
    pop.innerHTML = `${headHtml}<div class="mcx-rack-slot-empty-notice">No hay efectos configurados en el Rack de Efectos.<br>Primero carga efectos en el rack (Panel derecho).</div>`;
  } else {
    const listHtml = [
      `<button type="button" class="mcx-rack-slot-item-btn${curSlot === -1 ? ' is-selected' : ''}" data-slot="-1"><span>✕</span><span>DESCONECTAR (OFF)</span></button>`,
      ...activeSlots.map((s: any) => {
        const cover = resolveSlotCover(s);
        const imgTag = cover ? `<div class="mcx-send-thumb-box"><img src="${cover}" class="mcx-send-thumb-img" alt="" /></div>` : `<span class="mcx-insert-badge">B${s.slot + 1}</span>`;
        return `<button type="button" class="mcx-rack-slot-item-btn${curSlot === s.slot ? ' is-selected' : ''}" data-slot="${s.slot}">${imgTag}<span>B${s.slot + 1}: ${s.name || s.algoId}</span></button>`;
      }),
    ].join('');
    pop.innerHTML = `${headHtml}<div class="mcx-rack-slot-popover-list">${listHtml}</div>`;
  }

  pop.querySelector('.mcx-insert-clear-btn')?.addEventListener('click', closeSlotPopover);
  pop.querySelectorAll<HTMLButtonElement>('.mcx-rack-slot-item-btn').forEach((btn) => {
    btn.addEventListener('click', () => { onSelect(parseInt(btn.dataset.slot ?? '-1', 10)); closeSlotPopover(); });
  });

  const onDocClick = (e: MouseEvent) => { if (!pop.contains(e.target as Node) && !anchorEl.contains(e.target as Node)) { closeSlotPopover(); document.removeEventListener('click', onDocClick); } };
  setTimeout(() => document.addEventListener('click', onDocClick), 10);
  pop.style.zIndex = '999999'; document.body.appendChild(pop); _activeSlotPop = pop;

  const rect = anchorEl.getBoundingClientRect(), popW = 280;
  pop.style.left = `${Math.max(10, Math.min(rect.left, window.innerWidth - popW - 16))}px`;
  pop.style.top = `${Math.max(10, Math.min(rect.bottom + 4, window.innerHeight - 340))}px`;
}

export function bindDrawerFxPickers(el: HTMLElement, opts: McxDrawerFxPickerOptions): void {
  const insertBtn = el.querySelector<HTMLButtonElement>('#mcx-btn-track-insert');
  insertBtn?.addEventListener('click', (ev) => {
    ev.stopPropagation();
    const p = opts.getPartIdx(), ps = opts.getPartState(p), slots = opts.getRackSlots?.() ?? [];
    openRackSlotPickerPopover({
      anchorEl: insertBtn, title: `INSERCIÓN DIRECTA P${String(p + 1).padStart(2, '0')}`,
      curSlot: ps.insertSlot ?? -1, rackSlots: slots,
      onSelect: (slot) => {
        ps.insertSlot = slot; opts.bridge.setPartInsertSlot(p, slot); syncInsertButtonUi(el, slot, slots);
        const tgts = opts.getSendTargets?.() ?? [], dupS = tgts.findIndex((s) => s === slot && slot >= 0);
        if (dupS >= 0) opts.setLcdLine2?.(`AVISO: B${slot + 1} ya en uso en Envío ${String.fromCharCode(65 + dupS)}`);
        else opts.setLcdLine2?.(`P${String(p + 1).padStart(2, '0')} INSERT: ${slot >= 0 ? `BAHÍA ${slot + 1}` : 'OFF'}`);
        opts.onPartUpdated?.(p, ps);
      },
    });
  });

  el.querySelector<HTMLButtonElement>('#mcx-btn-clear-insert')?.addEventListener('click', (ev) => {
    ev.stopPropagation();
    const p = opts.getPartIdx(), ps = opts.getPartState(p); ps.insertSlot = -1; opts.bridge.setPartInsertSlot(p, -1);
    syncInsertButtonUi(el, -1, opts.getRackSlots?.() ?? []); opts.setLcdLine2?.(`P${String(p + 1).padStart(2, '0')} INSERT: OFF`);
    opts.onPartUpdated?.(p, ps);
  });
  el.querySelector<HTMLButtonElement>('#mcx-btn-lock-part-fx')?.addEventListener('click', (ev) => {
    ev.stopPropagation();
    const p = opts.getPartIdx(), ps = opts.getPartState(p); ps.lockPartFx = !ps.lockPartFx;
    syncLockPartFxButton(el, Boolean(ps.lockPartFx)); opts.setLcdLine2?.(`P${String(p + 1).padStart(2, '0')} LOCK FX: ${ps.lockPartFx ? 'ON' : 'OFF'}`);
    opts.onPartUpdated?.(p, ps);
  });

  el.querySelectorAll<HTMLElement>('[data-send-target]').forEach((card) => {
    card.addEventListener('click', (ev) => {
      ev.stopPropagation();
      const bus = parseInt(card.dataset.sendTarget ?? '-1', 10);
      if (bus < 0 || bus >= 4) return;
      const slots = opts.getRackSlots?.() ?? [], tgts = opts.getSendTargets?.() ?? [0, 1, 2, 3];
      const curSlot = tgts[bus] ?? -1, busLetter = String.fromCharCode(65 + bus);
      openRackSlotPickerPopover({
        anchorEl: card, title: `RUTEAR ENVÍO ${busLetter} (BUS ${bus + 1})`,
        curSlot, rackSlots: slots,
        onSelect: (slot) => {
          opts.bridge.setSendSlotTarget(bus, slot); opts.onSetSendTarget?.(bus, slot);
          syncSendTargetButtons(el, opts.getSendTargets?.(), slots, opts.knobsMgr);
          opts.setLcdLine2?.(`ENVÍO ${busLetter}: ${slot >= 0 ? `BAHÍA ${slot + 1}` : 'DESCONECTADO (OFF)'}`);
        },
      });
    });
  });
}
