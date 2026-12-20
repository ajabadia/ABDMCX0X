/** ABDMCX0X — Compact Piano Roll pattern library bar UI & i18n helpers. */
import type { SequenceEntry } from './McxSequenceLibrary';

export type SeqBarLocale = 'es' | 'en';

export interface SeqBarI18n {
  label: string; empty: string; load: string; save: string; imp: string; namePlaceholder: string; ariaSelect: string;
  saved: (name: string) => string; loaded: (count: number) => string; errSave: string; errLoad: string;
}

const I18N: Record<SeqBarLocale, SeqBarI18n> = {
  es: {
    label: 'PATRONES:', empty: '— Sin patrones —', load: 'Cargar', save: 'Guardar', imp: 'Import .mid',
    namePlaceholder: 'Nombre...', ariaSelect: 'Biblioteca de patrones',
    saved: (n) => `Guardado: ${n}`, loaded: (c) => `Cargado (${c} notas)`,
    errSave: 'Error al guardar', errLoad: 'Error al cargar',
  },
  en: {
    label: 'PATTERNS:', empty: '— No patterns —', load: 'Load', save: 'Save', imp: 'Import .mid',
    namePlaceholder: 'Name...', ariaSelect: 'Pattern library',
    saved: (n) => `Saved: ${n}`, loaded: (c) => `Loaded (${c} notes)`,
    errSave: 'Save error', errLoad: 'Load error',
  },
};

export interface SequenceBarDom {
  bar: HTMLDivElement;
  caption: HTMLSpanElement;
  sel: HTMLSelectElement;
  loadBtn: HTMLButtonElement;
  nameInput: HTMLInputElement;
  saveBtn: HTMLButtonElement;
  importBtn: HTMLButtonElement;
  importInput: HTMLInputElement;
  statusEl: HTMLSpanElement;
  locale: SeqBarLocale;
  timer?: ReturnType<typeof setTimeout>;
}

export const resolveSeqLocale = (loc?: string): SeqBarLocale =>
  String(loc || '').toLowerCase().startsWith('en') ? 'en' : 'es';

export const getSeqBarI18n = (loc?: string): SeqBarI18n => I18N[resolveSeqLocale(loc)];

export function setBarLocale(ui: SequenceBarDom, loc?: string): SeqBarI18n {
  ui.locale = resolveSeqLocale(loc);
  const t = I18N[ui.locale];
  ui.caption.textContent = t.label;
  ui.sel.setAttribute('aria-label', t.ariaSelect);
  ui.loadBtn.textContent = t.load;
  ui.nameInput.placeholder = t.namePlaceholder;
  ui.saveBtn.textContent = t.save;
  ui.importBtn.textContent = t.imp;
  return t;
}

export function renderBarOptions(ui: SequenceBarDom, entries: readonly SequenceEntry[], preferred?: string): void {
  const t = I18N[ui.locale];
  const prev = ui.sel.value;
  if (!entries.length) {
    const emptyOpt = document.createElement('option');
    emptyOpt.value = ''; emptyOpt.textContent = t.empty; emptyOpt.disabled = true; emptyOpt.selected = true;
    ui.sel.replaceChildren(emptyOpt);
    ui.sel.disabled = true; ui.loadBtn.disabled = true;
    return;
  }
  ui.sel.disabled = false; ui.loadBtn.disabled = false;
  ui.sel.replaceChildren(...entries.map((e) => {
    const opt = document.createElement('option');
    opt.value = e.file; opt.textContent = `${e.name} · ${e.bpm} BPM`;
    return opt;
  }));
  const chosen = (preferred && entries.some((e) => e.file === preferred) ? preferred : null)
    ?? (prev && entries.some((e) => e.file === prev) ? prev : null)
    ?? entries[0].file;
  ui.sel.value = chosen;
}

export function flashBarStatus(ui: SequenceBarDom, msg: string, isError = false): void {
  if (ui.timer) clearTimeout(ui.timer);
  ui.statusEl.textContent = msg;
  ui.statusEl.title = msg;
  ui.statusEl.classList.toggle('is-error', isError);
  ui.timer = setTimeout(() => {
    ui.statusEl.textContent = ''; ui.statusEl.title = ''; ui.statusEl.classList.remove('is-error');
  }, 3500);
}

export function createSequenceBarDom(initialLocale: string | undefined, onLoad: () => void, onSave: () => void, onImportFile?: (file: File) => void): SequenceBarDom {
  const bar = document.createElement('div'); bar.className = 'abd-seq-lib-bar';
  const caption = document.createElement('span'); caption.className = 'abd-seq-lib-label';
  const sel = document.createElement('select'); sel.id = 'abd-seq-lib-sel'; sel.className = 'abd-pr-select abd-seq-lib-select';
  const loadBtn = document.createElement('button'); loadBtn.type = 'button'; loadBtn.className = 'abd-pr-btn';
  loadBtn.addEventListener('click', onLoad);
  const nameInput = document.createElement('input');
  nameInput.type = 'text'; nameInput.className = 'abd-seq-lib-input'; nameInput.maxLength = 64;
  nameInput.addEventListener('keydown', (ev) => {
    ev.stopPropagation();
    if (ev.key === 'Enter') { ev.preventDefault(); onSave(); }
  });
  const saveBtn = document.createElement('button'); saveBtn.type = 'button'; saveBtn.className = 'abd-pr-btn';
  saveBtn.addEventListener('click', onSave);
  const importInput = document.createElement('input');
  importInput.type = 'file'; importInput.accept = '.mid,.midi,.abdseq'; importInput.hidden = true;
  const importBtn = document.createElement('button'); importBtn.type = 'button'; importBtn.className = 'abd-pr-btn';
  importBtn.addEventListener('click', () => importInput.click());
  importInput.addEventListener('change', () => {
    const f = importInput.files?.[0];
    importInput.value = '';
    if (f) onImportFile?.(f);
  });
  const statusEl = document.createElement('span'); statusEl.className = 'abd-seq-lib-status';
  statusEl.setAttribute('aria-live', 'polite');
  bar.append(caption, sel, loadBtn, nameInput, saveBtn, importBtn, importInput, statusEl);
  const ui: SequenceBarDom = { bar, caption, sel, loadBtn, nameInput, saveBtn, importBtn, importInput, statusEl, locale: resolveSeqLocale(initialLocale) };
  setBarLocale(ui, ui.locale);
  renderBarOptions(ui, []);
  return ui;
}
