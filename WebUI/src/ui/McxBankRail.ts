/**
 * ABDMCX0X -- McxBankRail.ts
 * Left vertical bank selector rail (A..H + Add Bank): mode state, click/dblclick routing and activity LEDs.
 */

import { SLOTS_PER_BANK, type McxBankLayoutData } from './McxBankLayout';
import { bindBankRailDrag } from './McxBankDrag';
import { renderBankRailHtml } from './McxBankRailRender';
import type { McxPartUiState } from './McxPartState';

export type McxBankRailMode = 'edit' | 'mute' | 'solo';

export interface McxBankRailCallbacks {
  onSelectBank: (bankIdx: number) => void;
  onAddBank: () => void;
  onDropPartOnBank: (fromBank: number, fromSlot: number, targetBank: number) => void;
  onToggleMuteBank?: (bankIdx: number, immediate?: boolean) => void;
  onToggleSoloBank?: (bankIdx: number) => void;
  onClearAllSolos?: () => void;
  onClearAllBankMutes?: () => void;
  onRequestRenameBank?: (bankIdx: number) => void;
  isMuteQuantized?: () => boolean;
  onToggleMuteQuantized?: () => void;
  getQueuedBankMutes?: () => ReadonlySet<number>;
}

const supportsNativeFocusGroup = (): boolean =>
  typeof HTMLElement !== 'undefined' && 'focusGroup' in HTMLElement.prototype;

export class McxBankRail {
  private readonly hostEl: HTMLElement;
  private readonly cbs: McxBankRailCallbacks;
  private bankCount = 2;
  private mode: McxBankRailMode = 'edit';
  private lastLayout: McxBankLayoutData | null = null;
  private lastParts: McxPartUiState[] | null = null;

  constructor(hostEl: HTMLElement, cbs: McxBankRailCallbacks) {
    this.hostEl = hostEl;
    this.cbs = cbs;
    this.bindEvents();
  }

  public getMode(): McxBankRailMode {
    return this.mode;
  }

  public setMode(next: McxBankRailMode): void {
    if (this.mode === next) return;
    const activeEl = document.activeElement as HTMLElement | null;
    const focusedToolbarBtn = Boolean(activeEl && this.hostEl.contains(activeEl) && activeEl.closest('[data-bank-mode]'));
    this.mode = next;
    if (this.lastLayout && this.lastParts) {
      this.render(this.lastLayout, this.lastParts);
    }
    if (focusedToolbarBtn) {
      this.hostEl.querySelector<HTMLButtonElement>(`[data-bank-mode="${next}"]`)?.focus();
    }
  }

  public render(layout: McxBankLayoutData, parts: McxPartUiState[]): void {
    this.lastLayout = layout;
    this.lastParts = parts;
    this.bankCount = layout.bankCount;
    this.hostEl.innerHTML = renderBankRailHtml({
      layout,
      parts,
      mode: this.mode,
      qBarOn: Boolean(this.cbs.isMuteQuantized?.()),
      queuedBanks: this.cbs.getQueuedBankMutes?.(),
    });
  }

  public updateActivity(layout: McxBankLayoutData, partPeaks?: number[], partMidiPeaks?: number[]): void {
    for (let b = 0; b < layout.bankCount; ++b) {
      let maxPeak = 0;
      for (let s = 0; s < SLOTS_PER_BANK; ++s) {
        const pid = layout.banks[b][s];
        if (pid === null) continue;
        const pk = Math.max(partPeaks?.[pid] ?? 0, partMidiPeaks?.[pid] ?? 0);
        if (pk > maxPeak) maxPeak = pk;
      }
      const fill = this.hostEl.querySelector<HTMLElement>(`[data-bank-act="${b}"]`);
      if (fill) fill.style.width = `${Math.round(Math.min(1, maxPeak) * 100)}%`;
    }
  }

  private bindEvents(): void {
    this.hostEl.addEventListener('click', (ev) => {
      const modeBtn = (ev.target as HTMLElement).closest<HTMLElement>('[data-bank-mode]');
      if (modeBtn) {
        const next = modeBtn.dataset.bankMode as McxBankRailMode | undefined;
        if (next === 'edit' || next === 'mute' || next === 'solo') {
          const wasFocused = document.activeElement === modeBtn || modeBtn.contains(document.activeElement);
          if (next === this.mode) {
            if (next === 'solo' || next === 'mute') {
              this.mode = 'edit';
              if (next === 'solo') this.cbs.onClearAllSolos?.();
              else this.cbs.onClearAllBankMutes?.();
              if (this.lastLayout && this.lastParts) this.render(this.lastLayout, this.lastParts);
              if (wasFocused) this.hostEl.querySelector<HTMLButtonElement>('[data-bank-mode="edit"]')?.focus();
            }
          } else {
            this.setMode(next);
          }
        }
        return;
      }
      const qBtn = (ev.target as HTMLElement).closest<HTMLElement>('[data-bank-qmute]');
      if (qBtn) { this.cbs.onToggleMuteQuantized?.(); return; }
      const bankBtn = (ev.target as HTMLElement).closest<HTMLButtonElement>('[data-bank-idx]');
      if (bankBtn) {
        if (bankBtn.disabled) return;
        const bankIdx = Number(bankBtn.dataset.bankIdx);
        if (this.mode === 'mute') { if (ev.shiftKey) this.cbs.onToggleMuteBank?.(bankIdx, true); else this.cbs.onToggleMuteBank?.(bankIdx); return; }
        if (this.mode === 'solo') { this.cbs.onToggleSoloBank?.(bankIdx); return; }
        this.cbs.onSelectBank(bankIdx);
        return;
      }
      const addBtn = (ev.target as HTMLElement).closest<HTMLElement>('[data-bank-add]');
      if (addBtn) this.cbs.onAddBank();
    });

    this.hostEl.addEventListener('dblclick', (ev) => {
      if (this.mode !== 'edit') return;
      const bankBtn = (ev.target as HTMLElement).closest<HTMLElement>('[data-bank-idx]');
      if (bankBtn) this.cbs.onRequestRenameBank?.(Number(bankBtn.dataset.bankIdx));
    });

    if (!supportsNativeFocusGroup()) {
      this.hostEl.addEventListener('focusin', (ev) => {
        const btn = (ev.target as HTMLElement).closest<HTMLButtonElement>('[data-bank-mode]');
        const toolbar = btn?.closest<HTMLElement>('.mcx-bank-mode-bar');
        if (!btn || !toolbar) return;
        toolbar.querySelectorAll<HTMLButtonElement>('[data-bank-mode]').forEach((item) => {
          item.tabIndex = item === btn ? 0 : -1;
        });
      });

      this.hostEl.addEventListener('keydown', (ev) => {
        if (ev.altKey || ev.ctrlKey || ev.metaKey) return;
        const btn = (ev.target as HTMLElement).closest<HTMLButtonElement>('[data-bank-mode]');
        const toolbar = btn?.closest<HTMLElement>('.mcx-bank-mode-bar');
        if (!btn || !toolbar) return;
        const items = [...toolbar.querySelectorAll<HTMLButtonElement>('[data-bank-mode]:not(:disabled)')];
        if (items.length === 0) return;
        const rtl = getComputedStyle(toolbar).direction === 'rtl';
        const forwardKey = rtl ? 'ArrowLeft' : 'ArrowRight';
        const backwardKey = rtl ? 'ArrowRight' : 'ArrowLeft';
        const idx = items.indexOf(btn);
        if (idx === -1) return;

        let nextIdx = -1;
        if (ev.key === forwardKey) nextIdx = (idx + 1) % items.length;
        else if (ev.key === backwardKey) nextIdx = (idx - 1 + items.length) % items.length;
        else if (ev.key === 'Home') nextIdx = 0;
        else if (ev.key === 'End') nextIdx = items.length - 1;
        if (nextIdx === -1) return;

        ev.preventDefault();
        items.forEach((item, i) => { item.tabIndex = i === nextIdx ? 0 : -1; });
        items[nextIdx].focus();
      });
    }

    bindBankRailDrag(
      this.hostEl,
      () => this.bankCount,
      (fromBank, fromSlot, targetBank) => this.cbs.onDropPartOnBank(fromBank, fromSlot, targetBank),
    );
  }
}
