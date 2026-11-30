/**
 * ABDMCX0X -- McxRenameBankModal.ts
 * Canonical WebFrame createModalDialog for renaming bank groups (A..H).
 * Strict line limit: < 120 lines. 100% tokenized CSS.
 */

import { createModalDialog } from '@abdsynths/shared/components';
import { t } from '../i18n/mcxI18n';
import { BANK_COLOR_VARS, BANK_LETTERS, MAX_BANK_NAME_LEN } from './McxBankLayout';

export interface McxRenameBankModalOptions {
  bankIdx: number;
  currentName: string;
  onSave: (bankIdx: number, nextName: string) => void;
}

const QUICK_TAGS = ['Drums', 'Bass', 'Synth', 'Keys', 'Pads', 'Leads', 'Perc', 'FX'] as const;

const esc = (s: string): string =>
  s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');

export function openRenameBankModal(opts: McxRenameBankModalOptions): HTMLDialogElement {
  document.querySelectorAll('dialog.mcx-rename-bank-dialog').forEach((prev) => {
    if (typeof (prev as HTMLDialogElement).close === 'function' && (prev as HTMLDialogElement).open) {
      (prev as HTMLDialogElement).close();
    }
    prev.remove();
  });

  const letter = BANK_LETTERS[opts.bankIdx] ?? '?';
  const chipsHtml = QUICK_TAGS.map(
    (tag) => `<button type="button" class="mcx-rename-chip" data-rename-chip="${tag}">${tag}</button>`,
  ).join('');

  const shell = createModalDialog({
    id: 'mcx-rename-bank-dialog',
    badge: `${t('mcx.bankLabel')} ${letter}`,
    title: t('mcx.bankRenameModalTitle'),
    className: 'mcx-rename-bank-dialog',
    modal: true,
    closeLabel: t('mcx.close'),
  });

  shell.dialog.style.setProperty('--bank-color', BANK_COLOR_VARS[opts.bankIdx] ?? BANK_COLOR_VARS[0]);
  shell.dialog.setAttribute('closedby', 'any');
  shell.dialog.setAttribute('aria-labelledby', 'mcx-rename-bank-title');
  shell.dialog.removeAttribute('role');
  shell.dialog.removeAttribute('aria-modal');
  shell.titleEl.id = 'mcx-rename-bank-title';

  shell.body.innerHTML = `
    <form method="dialog" class="mcx-rename-modal-form" style="display:flex; flex-direction:column; gap:10px;">
      <label class="mcx-rename-modal-label" for="mcx-rename-bank-input">${esc(t('mcx.bankRenameFieldLabel'))}</label>
      <div class="mcx-rename-modal-input-row">
        <input type="text" id="mcx-rename-bank-input" class="mcx-rename-modal-input"
          value="${esc(opts.currentName)}" maxlength="${MAX_BANK_NAME_LEN}"
          placeholder="${esc(t('mcx.bankRenamePlaceholder'))}" autocomplete="off" autofocus />
        <span class="mcx-rename-modal-counter" data-rename-counter>${opts.currentName.length}/${MAX_BANK_NAME_LEN}</span>
      </div>
      <div class="mcx-rename-modal-tags-wrap">
        <span class="mcx-rename-modal-tags-lbl">${esc(t('mcx.bankRenameSuggestions'))}</span>
        <div class="mcx-rename-modal-chips">${chipsHtml}</div>
      </div>
      <div class="mcx-rename-modal-foot" style="display:flex; justify-content:space-between; align-items:center; margin-top:8px;">
        <button type="submit" value="clear" formnovalidate class="mcx-rename-modal-btn is-ghost">${esc(t('mcx.bankRenameClear'))}</button>
        <div class="mcx-rename-modal-foot-right" style="display:flex; gap:8px;">
          <button type="submit" value="cancel" formnovalidate class="mcx-rename-modal-btn">${esc(t('mcx.cancel'))}</button>
          <button type="submit" value="save" class="mcx-rename-modal-btn is-primary">${esc(t('mcx.save'))}</button>
        </div>
      </div>
    </form>`;

  const form = shell.body.querySelector<HTMLFormElement>('form')!;
  const input = shell.body.querySelector<HTMLInputElement>('#mcx-rename-bank-input')!;
  const counter = shell.body.querySelector<HTMLElement>('[data-rename-counter]')!;
  const updateCounter = () => { counter.textContent = `${input.value.length}/${MAX_BANK_NAME_LEN}`; };

  input.addEventListener('input', updateCounter);
  shell.dialog.addEventListener('click', (ev) => {
    const chip = (ev.target as HTMLElement).closest<HTMLElement>('[data-rename-chip]');
    if (!chip) return;
    input.value = chip.dataset.renameChip ?? '';
    updateCounter();
    input.focus();
  });

  shell.dialog.addEventListener('close', () => {
    const action = shell.dialog.returnValue;
    shell.dialog.returnValue = '';
    if (action === 'save') opts.onSave(opts.bankIdx, input.value);
    else if (action === 'clear') opts.onSave(opts.bankIdx, '');
    shell.dialog.remove();
    shell.destroy();
  });

  shell.open();

  if (typeof HTMLDialogElement === 'undefined' || !HTMLDialogElement.prototype.showModal) {
    let clickedValue = '';
    form.querySelectorAll<HTMLButtonElement>('button[type="submit"]').forEach((btn) => {
      btn.addEventListener('click', () => { clickedValue = btn.getAttribute('value') || ''; });
    });
    form.addEventListener('submit', (ev) => {
      ev.preventDefault();
      const sub = (ev as SubmitEvent).submitter as HTMLElement | null;
      shell.dialog.returnValue = sub?.getAttribute?.('value') || clickedValue || 'save';
      clickedValue = '';
      shell.dialog.removeAttribute('open');
      shell.dialog.dispatchEvent(new Event('close'));
    });
  }

  input.focus();
  input.select();
  return shell.dialog;
}
