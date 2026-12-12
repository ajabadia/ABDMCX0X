/* ABDMCX0X -- McxStepStripSoloAndRename.test.ts: Phase 13 step strip modes, DAW solo hierarchy and
 * bank rename dialog. The rail, pins and live mute live in McxBankInteractions.test.ts (split 2026-11-30). */

import { beforeEach, describe, expect, it } from 'vitest';
import { getBankName, isBankMuted, isBankSoloed } from './McxBankLayout';
import { mountMixerHarness, resetMixerState } from './McxBankInteractionsFixtures';

describe('Phase 13 step strip, solo hierarchy and bank rename', () => {
  beforeEach(resetMixerState);

  it('añade PART SOLO junto a PART MUTE en la tira superior, permite múltiples SOLO y desmutea al activar SOLO', () => {
    const { bridge, stripHost, state } = mountMixerHarness();

    const modeIds = Array.from(stripHost.querySelectorAll<HTMLElement>('[data-step-mode]')).map(
      (btn) => btn.dataset.stepMode,
    );
    expect(modeIds.slice(0, 3)).toEqual(['part-select', 'part-mute', 'part-solo']);

    // Mutear P1 antes de activarle SOLO -> activar SOLO debe desmutearla
    stripHost.querySelector<HTMLButtonElement>('[data-step-mode="part-mute"]')?.click();
    stripHost.querySelector<HTMLButtonElement>('.abd-step-pad__btn[data-pad="1"]')?.click();
    expect(state.partsState[0].mute).toBe(true);

    stripHost.querySelector<HTMLButtonElement>('[data-step-mode="part-solo"]')?.click();

    const pad1 = stripHost.querySelector<HTMLButtonElement>('.abd-step-pad__btn[data-pad="1"]')!;
    const pad10 = stripHost.querySelector<HTMLButtonElement>('.abd-step-pad__btn[data-pad="10"]')!;
    const pad2 = stripHost.querySelector<HTMLButtonElement>('.abd-step-pad__btn[data-pad="2"]')!;

    pad1.click();
    pad10.click();

    expect(state.partsState[0].solo).toBe(true);
    expect(state.partsState[0].mute).toBe(false);
    expect(bridge.setParam).toHaveBeenCalledWith(0, 'partMute', 0);
    expect(state.partsState[9].solo).toBe(true);
    expect(state.partsState[1].solo).toBe(false);
    expect(state.partsState[1].mute).toBe(false);
    expect(pad1.classList.contains('is-solo')).toBe(true);
    expect(pad10.classList.contains('is-solo')).toBe(true);
    expect(pad2.classList.contains('is-muted')).toBe(true);
    expect(document.getElementById('mcx-solo-clear-btn')?.hidden).toBe(false);
  });

  it('monta la tira de 16 pads a la izquierda y los 6 modos en matriz de 2 filas a la derecha sin cabecera MODE', () => {
    const { stripHost } = mountMixerHarness();

    expect(stripHost.classList.contains('abd-step-strip--modes-right')).toBe(true);
    expect(stripHost.querySelector('.abd-step-strip__module-header')).toBeNull();
    const grid = stripHost.querySelector<HTMLElement>('.abd-step-strip__modes-grid.is-matrix');
    expect(grid).not.toBeNull();
    expect(grid?.style.getPropertyValue('--mode-rows')).toBe('2');
    expect(grid?.style.getPropertyValue('--mode-cols')).toBe('3');
    expect(grid?.querySelectorAll('[data-step-mode]')).toHaveLength(6);

    const children = Array.from(stripHost.children);
    expect(children[0]?.classList.contains('abd-step-strip__pads')).toBe(true);
    expect(children[1]?.classList.contains('abd-step-strip__left')).toBe(true);
  });

  it('aplica jerarquía DAW de 2 niveles (Solo grupo respeta Mute hijo, Solo hijo vence bus muteado) y 2.º clic en SOLO restaura todo', () => {
    const { bridge, railHost, partList, state } = mountMixerHarness();

    // Regla 1 (Mismo nivel Grupo): Mutear Banco B y luego activar SOLO al Banco B -> se desmutea el grupo y 2.º clic en SOLO restaura su mute
    railHost.querySelector<HTMLButtonElement>('[data-bank-mode="mute"]')?.click();
    railHost.querySelector<HTMLButtonElement>('[data-bank-idx="1"]')?.click();
    expect(isBankMuted(state.bankLayout, 1)).toBe(true);

    railHost.querySelector<HTMLButtonElement>('[data-bank-mode="solo"]')?.click();
    expect(railHost.querySelector('[data-bank-add]')).toBeNull();
    railHost.querySelector<HTMLButtonElement>('[data-bank-idx="1"]')?.click();
    expect(state.bankLayout.activeBank).toBe(0);
    expect(isBankSoloed(state.bankLayout, 1)).toBe(true);
    expect(isBankMuted(state.bankLayout, 1)).toBe(false);
    expect(railHost.querySelector('[data-bank-idx="1"]')?.classList.contains('is-solo')).toBe(true);
    expect(railHost.querySelector('[data-bank-idx="0"]')?.classList.contains('is-solo-silenced')).toBe(true);
    expect(document.getElementById('mcx-solo-clear-btn')?.hidden).toBe(false);

    // 2.º clic en el botón SOLO superior limpia todos los solos y restaura el mute previo de Banco B
    railHost.querySelector<HTMLButtonElement>('[data-bank-mode="solo"]')?.click();
    expect(isBankSoloed(state.bankLayout, 1)).toBe(false);
    expect(isBankMuted(state.bankLayout, 1)).toBe(true);
    expect(document.getElementById('mcx-solo-clear-btn')?.hidden).toBe(true);
    expect(state.refs.bankRail?.getMode()).toBe('edit');

    // Limpiar mute del Banco B y probar Regla 2: pista hija muteada permanece en Mute aunque su grupo pase a Solo
    railHost.querySelector<HTMLButtonElement>('[data-bank-mode="mute"]')?.click();
    railHost.querySelector<HTMLButtonElement>('[data-bank-mode="mute"]')?.click();
    railHost.querySelector<HTMLButtonElement>('[data-bank-idx="1"]')?.click(); // Ver Banco B
    partList.querySelector<HTMLButtonElement>('.mcx-strip[data-part="9"] [data-act="mute"]')?.click(); // B2 Mute
    expect(state.partsState[9].mute).toBe(true);

    railHost.querySelector<HTMLButtonElement>('[data-bank-mode="solo"]')?.click();
    railHost.querySelector<HTMLButtonElement>('[data-bank-idx="1"]')?.click(); // Solo Banco B
    expect(isBankSoloed(state.bankLayout, 1)).toBe(true);
    expect(state.partsState[9].mute).toBe(true);
    expect(partList.querySelector('.mcx-strip[data-part="9"]')?.classList.contains('is-muted')).toBe(true);
    expect(partList.querySelector('.mcx-strip[data-part="8"]')?.classList.contains('is-bank-silenced')).toBe(false);

    // Quitar solo del grupo y probar Regla 3 y 4: grupo B muteado + B2 muteada -> Solo en B2 desmutea solo B2 y pasa por el bus muteado
    railHost.querySelector<HTMLButtonElement>('[data-bank-mode="solo"]')?.click();
    railHost.querySelector<HTMLButtonElement>('[data-bank-mode="mute"]')?.click();
    railHost.querySelector<HTMLButtonElement>('[data-bank-idx="1"]')?.click(); // Mute Banco B (B1..B8 silenciadas)
    expect(isBankMuted(state.bankLayout, 1)).toBe(true);

    partList.querySelector<HTMLButtonElement>('.mcx-strip[data-part="9"] [data-act="solo"]')?.click();
    expect(state.partsState[9].solo).toBe(true);
    expect(state.partsState[9].mute).toBe(false);
    expect(isBankMuted(state.bankLayout, 1)).toBe(true);
    expect(bridge.setParam).toHaveBeenCalledWith(9, 'partMute', 0);
    expect(partList.querySelector('.mcx-strip[data-part="9"] [data-act="solo"]')?.classList.contains('is-solo')).toBe(true);
    expect(partList.querySelector('.mcx-strip[data-part="9"]')?.classList.contains('is-bank-silenced')).toBe(false);
    expect(partList.querySelector('.mcx-strip[data-part="8"]')?.classList.contains('is-bank-silenced')).toBe(true);

    // 2.º clic en SOLO restaura Mute tanto de B2 como del Banco B
    railHost.querySelector<HTMLButtonElement>('[data-bank-mode="solo"]')?.click();
    railHost.querySelector<HTMLButtonElement>('[data-bank-mode="solo"]')?.click();
    expect(state.partsState[9].solo).toBe(false);
    expect(state.partsState[9].mute).toBe(true);
    expect(isBankMuted(state.bankLayout, 1)).toBe(true);
    expect(document.getElementById('mcx-solo-clear-btn')?.hidden).toBe(true);
  });

  it('abre modal nativa <dialog> para renombrar grupos con chips, limpiar o cancelar y persiste en bankLayout JSON', () => {
    const { bridge, railHost, state } = mountMixerHarness();

    const renameBtn = document.getElementById('mcx-rename-bank-btn')!;
    expect(renameBtn.textContent).toContain('Renombrar');

    renameBtn.click();
    const dlgA = document.querySelector<HTMLDialogElement>('dialog.mcx-rename-bank-dialog')!;
    expect(dlgA).not.toBeNull();
    expect(dlgA.getAttribute('closedby')).toBe('any');
    expect(dlgA.getAttribute('aria-labelledby')).toBe('mcx-rename-bank-dialog-title');
    expect(dlgA.getAttribute('role')).toBeNull();
    expect(dlgA.getAttribute('aria-modal')).toBeNull();

    const inputA = dlgA.querySelector<HTMLInputElement>('#mcx-rename-bank-input')!;
    inputA.value = '  Drums A  ';
    dlgA.querySelector<HTMLButtonElement>('button[value="save"]')?.click();

    expect(document.querySelector('dialog.mcx-rename-bank-dialog')).toBeNull();
    expect(getBankName(state.bankLayout, 0)).toBe('Drums A');
    expect(document.getElementById('mcx-active-bank-pill')?.textContent).toBe('BANCO A · Drums A');
    expect(railHost.querySelector('[data-bank-idx="0"]')?.textContent).toContain('Drums A');
    const lastJsonCall = bridge.setBankLayout.mock.calls.at(-1)?.[0] as string;
    expect(JSON.parse(lastJsonCall).bankNames).toEqual(['Drums A', '']);

    // Cancelar conserva el nombre actual sin cambios
    renameBtn.click();
    const dlgCancel = document.querySelector<HTMLDialogElement>('dialog.mcx-rename-bank-dialog')!;
    dlgCancel.querySelector<HTMLInputElement>('#mcx-rename-bank-input')!.value = 'Descartado';
    dlgCancel.querySelector<HTMLButtonElement>('button[value="cancel"]')?.click();
    expect(getBankName(state.bankLayout, 0)).toBe('Drums A');

    // Doble clic en Banco B abre la modal para B sin cambiar el banco activo (A), permite chip y Quitar nombre
    railHost.querySelector<HTMLButtonElement>('[data-bank-idx="1"]')?.dispatchEvent(new MouseEvent('dblclick', { bubbles: true }));
    const dlgB = document.querySelector<HTMLDialogElement>('dialog.mcx-rename-bank-dialog')!;
    dlgB.querySelector<HTMLButtonElement>('[data-rename-chip="Bass"]')?.click();
    expect(dlgB.querySelector<HTMLInputElement>('#mcx-rename-bank-input')?.value).toBe('Bass');
    dlgB.querySelector<HTMLButtonElement>('button[value="save"]')?.click();

    expect(state.bankLayout.activeBank).toBe(0);
    expect(getBankName(state.bankLayout, 1)).toBe('Bass');
    railHost.querySelector<HTMLButtonElement>('[data-bank-idx="1"]')?.click();
    expect(document.getElementById('mcx-active-bank-pill')?.textContent).toBe('BANCO B · Bass');

    // Quitar nombre deja el banco solo con su letra
    renameBtn.click();
    document.querySelector<HTMLButtonElement>('dialog.mcx-rename-bank-dialog button[value="clear"]')?.click();
    expect(getBankName(state.bankLayout, 1)).toBe('');
    expect(document.getElementById('mcx-active-bank-pill')?.textContent).toBe('BANCO B');
  });
});
