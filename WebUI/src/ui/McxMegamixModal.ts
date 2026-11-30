/**
 * ABDMCX0X -- McxMegamixModal.ts
 * Modeless bar-quantized Megamix UI wrapping McxMegamixController.
 * Canonical WebFrame createModalDialog implementation (< 90 lines).
 */

import '../styles/mcx-megamix.css';
import { createModalDialog, type ModalDialogInstance } from '@abdsynths/shared/components';
import type { McxMegamixController } from '../app/McxMegamixController';
import { pickJsonFile } from '../app/McxPerformancePersistence';

export class McxMegamixModal {
  private readonly shell: ModalDialogInstance;
  private readonly ctrl: McxMegamixController;
  private readonly isPlayingFn: () => boolean;

  constructor(ctrl: McxMegamixController, isPlayingFn: () => boolean) {
    this.ctrl = ctrl;
    this.isPlayingFn = isPlayingFn;
    this.shell = createModalDialog({
      id: 'mcx-megamix-dialog',
      badge: 'MEGAMIX',
      title: 'LANZADOR DE PROYECTOS MEGAMIX',
      subtitle: 'Bar-Quantized Switcher',
      className: 'mcx-megamix-dialog',
      closeLabel: 'Cerrar (Esc)',
    });
    this.bindEvents();
  }

  public isOpen(): boolean { return this.shell.isOpen(); }
  public toggle(): void { if (this.isOpen()) this.close(); else this.open(); }
  public open(): void {
    this.syncTheme();
    this.render();
    this.shell.open();
  }
  public close(): void { this.shell.close(); }
  public syncTheme(): void {
    const t = document.documentElement.getAttribute('data-theme');
    if (t) this.shell.dialog.setAttribute('data-theme', t);
  }
  public refresh(): void { if (this.isOpen()) this.render(); }

  private render(): void {
    const q = this.ctrl.quantizeBars, lock = this.ctrl.keepTempo;
    this.shell.actionsWrap.innerHTML = `
      <button type="button" class="btn btn-xs btn-outline" data-mx-act="qbars">Q: ${q}B</button>
      <button type="button" class="btn btn-xs btn-outline${lock ? ' is-active' : ''}" data-mx-act="bpm-lock">BPM: ${lock ? 'LOCK' : 'PROJ'}</button>
    `;
    this.shell.actionsWrap.appendChild(this.shell.closeBtn);

    const cards = this.ctrl.slots.map((s, i) => {
      const cls = ['mcx-megamix-card', this.ctrl.activeIndex === i ? 'is-active' : '', this.ctrl.queuedIndex === i ? 'is-queued' : '', !s ? 'is-empty' : ''].filter(Boolean).join(' ');
      const stateTag = this.ctrl.queuedIndex === i ? 'QUEUED' : (this.ctrl.activeIndex === i ? 'LIVE' : (s ? `${Math.round(s.bpm)} BPM` : 'EMPTY'));
      return `
        <div class="${cls}" data-mx-slot="${i}">
          <div class="mcx-megamix-slot-top"><strong>M${i + 1}</strong><span class="mcx-megamix-meta">${stateTag}</span></div>
          <div class="mcx-megamix-name">${s ? s.name : 'Empty Slot'}</div>
          <div class="mcx-megamix-acts">
            <button type="button" class="btn btn-xs btn-outline" data-mx-act="cap" data-slot="${i}">CAP</button>
            <button type="button" class="btn btn-xs btn-outline" data-mx-act="load" data-slot="${i}">LOAD</button>
            ${s ? `<button type="button" class="btn btn-xs btn-outline${this.ctrl.queuedIndex === i ? ' is-active' : ''}" data-mx-act="go" data-slot="${i}">GO</button>` : ''}
            ${s ? `<button type="button" class="btn btn-xs btn-outline" data-mx-act="clr" data-slot="${i}">✕</button>` : ''}
          </div>
        </div>`;
    }).join('');

    this.shell.body.innerHTML = `<div class="mcx-megamix-grid">${cards}</div>`;
  }

  private bindEvents(): void {
    this.shell.dialog.addEventListener('click', (e) => {
      const btn = (e.target as HTMLElement).closest<HTMLElement>('[data-mx-act]');
      if (!btn) return;
      const act = btn.dataset.mxAct, idx = Number(btn.dataset.slot ?? -1);
      if (act === 'close') this.close();
      else if (act === 'qbars') this.ctrl.setQuantizeBars(this.ctrl.quantizeBars === 1 ? 2 : (this.ctrl.quantizeBars === 2 ? 4 : 1));
      else if (act === 'bpm-lock') this.ctrl.setKeepTempo(!this.ctrl.keepTempo);
      else if (act === 'cap') this.ctrl.captureCurrent(idx);
      else if (act === 'load') pickJsonFile('.mcxprj,.json', (txt, fn) => this.ctrl.loadProjectJson(idx, fn.replace(/\.(mcxprj|json)$/i, ''), txt));
      else if (act === 'go') this.ctrl.queueSlot(idx, this.isPlayingFn());
      else if (act === 'clr') this.ctrl.clearSlot(idx);
    });
  }

  public destroy(): void { this.shell.destroy(); }
}
