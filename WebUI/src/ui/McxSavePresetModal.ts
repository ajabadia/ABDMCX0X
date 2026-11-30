/**
 * ABDMCX0X — McxSavePresetModal.ts
 * Modal for saving single Part presets (.abdpart) or full 16-part Multi presets (.abdmulti).
 * Canonical WebFrame createModalDialog implementation (< 110 lines).
 */

import { CATEGORY_32_PALETTE, getBankCategoryLabel } from '@abdsynths/shared/components/bank/bankCategories.js';
import { createModalDialog, type ModalDialogInstance } from '@abdsynths/shared/components';
import { t } from '../i18n/mcxI18n';

export interface McxSavePresetOptions {
  type: 'part' | 'multi';
  partIndex?: number;
  initialName?: string;
  initialCategory?: number;
  sublibraries?: string[];
  onSave: (payload: {
    type: 'part' | 'multi';
    partIndex?: number;
    name: string;
    sublibrary: string;
    categoryId: number;
    author: string;
    isSelfContained: boolean;
  }) => void;
}

export class McxSavePresetModal {
  private shell: ModalDialogInstance | null = null;

  constructor(private options: McxSavePresetOptions) {}

  public open(): void {
    if (this.shell) return;

    const isMulti = this.options.type === 'multi';
    const badge = isMulti ? 'MULTI' : `P${String((this.options.partIndex ?? 0) + 1).padStart(2, '0')}`;
    const title = isMulti ? t('mcx.saveMultiTitle') : t('mcx.savePartTitle');
    const sublibs = this.options.sublibraries?.length ? this.options.sublibraries : ['User', 'Bass', 'Leads', 'Pads', 'Drums'];
    const defName = this.options.initialName || (isMulti ? 'My Multi 01' : `Part ${(this.options.partIndex ?? 0) + 1} Sound`);
    const defCat = this.options.initialCategory ?? (isMulti ? 0 : 3);

    this.shell = createModalDialog({
      id: 'mcx-save-preset-dialog',
      badge,
      title,
      className: 'mcx-settings-dialog mcx-save-modal',
      closeLabel: t('mcx.close'),
      modal: true,
    });

    this.shell.body.innerHTML = `
      <div class="mcx-settings-body">
        <div class="mcx-field-row">
          <label class="mcx-field-label">${t('mcx.saveName')}</label>
          <input type="text" class="mcx-input-text" id="save-name" value="${defName}" maxlength="64" />
        </div>
        <div class="mcx-field-row">
          <label class="mcx-field-label">${t('mcx.saveSublib')}</label>
          <input type="text" class="mcx-input-text" id="save-sublib" list="sublib-list" value="${sublibs[0]}" />
          <datalist id="sublib-list">${sublibs.map((s) => `<option value="${s}">`).join('')}</datalist>
        </div>
        <div class="mcx-field-row">
          <label class="mcx-field-label">${t('mcx.saveCategory')}</label>
          <select class="mcx-select" id="save-cat">
            ${CATEGORY_32_PALETTE.map((c) => `<option value="${c.slot}"${c.slot === defCat ? ' selected' : ''}>${c.slot}: ${getBankCategoryLabel(c.slot)}</option>`).join('')}
          </select>
        </div>
        <div class="mcx-field-row">
          <label class="mcx-field-label">${t('mcx.saveAuthor')}</label>
          <input type="text" class="mcx-input-text" id="save-author" value="User" maxlength="48" />
        </div>
        <div class="mcx-field-row">
          <label class="mcx-field-label">${t('mcx.savePackageMode')}</label>
          <label class="mcx-checkbox-label">
            <input type="checkbox" id="save-bundle" />
            <span>${t('mcx.saveBundleHint')}</span>
          </label>
        </div>
      </div>
      <div class="mcx-settings-footer">
        <button type="button" class="btn btn-outline" data-act="close">${t('mcx.cancel')}</button>
        <button type="button" class="btn btn-primary" data-act="confirm">${t('mcx.save')}</button>
      </div>
    `;

    this.shell.body.querySelectorAll('[data-act="close"]').forEach((btn) => btn.addEventListener('click', () => this.close()));
    this.shell.body.querySelector('[data-act="confirm"]')?.addEventListener('click', () => {
      const name = (this.shell?.dialog?.querySelector('#save-name') as HTMLInputElement)?.value.trim() || 'Preset';
      const sublib = (this.shell?.dialog?.querySelector('#save-sublib') as HTMLInputElement)?.value.trim() || 'User';
      const catId = parseInt((this.shell?.dialog?.querySelector('#save-cat') as HTMLSelectElement)?.value || '0', 10);
      const author = (this.shell?.dialog?.querySelector('#save-author') as HTMLInputElement)?.value.trim() || 'User';
      const isSelfContained = (this.shell?.dialog?.querySelector('#save-bundle') as HTMLInputElement)?.checked ?? false;

      this.options.onSave({
        type: this.options.type,
        partIndex: this.options.partIndex,
        name,
        sublibrary: sublib,
        categoryId: catId,
        author,
        isSelfContained,
      });
      this.close();
    });

    this.shell.open();
  }

  public close(): void {
    if (!this.shell) return;
    this.shell.destroy();
    this.shell = null;
  }
}
