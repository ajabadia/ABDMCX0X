/* ABDMCX0X -- McxBankInteractions.test.ts: Phase 13 bank rail, pins and live mute. The step strip,
 * DAW solo hierarchy and the rename dialog live in McxStepStripSoloAndRename.test.ts (split 2026-11-30). */

import { beforeEach, describe, expect, it } from 'vitest';
import type { McxHostBridge } from '../bridge/McxHostBridge';
import { McxPartEngineBridge } from '../bridge/McxPartEngineBridge';
import { hasPinnedInBank, isBankMuted } from './McxBankLayout';
import { areAllPinnedInBank } from './McxBankLayoutOps';
import { mountMixerHarness, resetMixerState } from './McxBankInteractionsFixtures';

describe('Phase 13 bank rail, pins and live mute', () => {
  beforeEach(resetMixerState);

  it('cambia correctamente A -> B -> A -> B pulsando el rail lateral sin perder refresco del mezclador', () => {
    const { railHost, partList, pill, state } = mountMixerHarness();

    expect(pill.textContent).toBe('BANCO A');
    expect(partList.querySelector('.mcx-strip-num')?.textContent).toBe('A1');

    railHost.querySelector<HTMLButtonElement>('[data-bank-idx="1"]')?.click();
    expect(state.bankLayout.activeBank).toBe(1);
    expect(pill.textContent).toBe('BANCO B');
    expect(partList.querySelector('.mcx-strip-num')?.textContent).toBe('B1');

    railHost.querySelector<HTMLButtonElement>('[data-bank-idx="0"]')?.click();
    expect(state.bankLayout.activeBank).toBe(0);
    expect(pill.textContent).toBe('BANCO A');
    expect(partList.querySelector('.mcx-strip-num')?.textContent).toBe('A1');

    railHost.querySelector<HTMLButtonElement>('[data-bank-idx="1"]')?.click();
    expect(state.bankLayout.activeBank).toBe(1);
    expect(pill.textContent).toBe('BANCO B');
    expect(partList.querySelector('.mcx-strip-num')?.textContent).toBe('B1');
  });

  it('crea Banco C al pulsar + C y activa sus 8 pistas limpias sin fijar', () => {
    const { bridge, railHost, partList, pill, state } = mountMixerHarness();

    railHost.querySelector<HTMLButtonElement>('[data-bank-add="1"]')?.click();
    expect(state.bankLayout.bankCount).toBe(3);
    expect(state.bankLayout.activeBank).toBe(2);
    expect(pill.textContent).toBe('BANCO C');
    expect(railHost.querySelectorAll('[data-bank-idx]')).toHaveLength(3);

    const nums = Array.from(partList.querySelectorAll('.mcx-strip-num')).map((el) => el.textContent);
    expect(nums).toEqual(['C1', 'C2', 'C3', 'C4', 'C5', 'C6', 'C7', 'C8']);
    expect(hasPinnedInBank(state.bankLayout, 2)).toBe(false);
    expect(partList.querySelector<HTMLButtonElement>('[data-act="move"]')?.disabled).toBe(false);
    expect(partList.querySelector<HTMLButtonElement>('[data-act="delete"]')?.disabled).toBe(false);
    expect(bridge.setParam).toHaveBeenCalledWith(16, 'partEnabled', 1);
    expect(bridge.setParam).toHaveBeenCalledWith(16, 'partMidiChannel', 1);
  });

  it('persiste Mute de grupo independiente de pistas y 2.º clic en MUTE limpia los mutes de grupo', () => {
    const { bridge, railHost, partList, state } = mountMixerHarness();

    expect(railHost.querySelectorAll('[data-bank-mute]')).toHaveLength(0);
    expect(railHost.querySelector('[data-bank-add]')).not.toBeNull();

    // Mute individual de pista A1 para comprobar que limpiar Mutes de grupo respeta el nivel pista
    partList.querySelector<HTMLButtonElement>('.mcx-strip[data-part="0"] [data-act="mute"]')?.click();
    expect(state.partsState[0].mute).toBe(true);

    railHost.querySelector<HTMLButtonElement>('[data-bank-mode="mute"]')?.click();
    expect(railHost.querySelector('[data-bank-add]')).toBeNull();

    railHost.querySelector<HTMLButtonElement>('[data-bank-idx="0"]')?.click();
    expect(isBankMuted(state.bankLayout, 0)).toBe(true);
    expect(railHost.querySelector('[data-bank-idx="0"]')?.classList.contains('is-muted')).toBe(true);
    expect(state.partsState[1].mute).toBe(false);
    expect(state.bankLayout.activeBank).toBe(0);
    expect(partList.querySelector('.mcx-strip[data-part="1"]')?.classList.contains('is-bank-silenced')).toBe(true);
    expect(bridge.setBankLayout).toHaveBeenCalled();

    railHost.querySelector<HTMLButtonElement>('[data-bank-idx="1"]')?.click();
    expect(isBankMuted(state.bankLayout, 1)).toBe(true);
    expect(railHost.querySelector('[data-bank-idx="1"]')?.classList.contains('is-muted')).toBe(true);
    expect(state.partsState[8].mute).toBe(false);
    expect(state.bankLayout.activeBank).toBe(0);

    railHost.querySelector<HTMLButtonElement>('[data-bank-mode="edit"]')?.click();
    expect(railHost.querySelector('[data-bank-add]')).not.toBeNull();

    railHost.querySelector<HTMLButtonElement>('[data-bank-idx="1"]')?.click();
    expect(state.bankLayout.activeBank).toBe(1);
    expect(railHost.querySelector('[data-bank-idx="1"]')?.classList.contains('is-muted')).toBe(true);
    expect(partList.querySelector('.mcx-strip[data-part="8"]')?.classList.contains('is-bank-silenced')).toBe(true);

    // Entrar en MUTE y volver a pulsar MUTE (2.º clic) limpia los mutes de grupo sin tocar el mute de A1
    railHost.querySelector<HTMLButtonElement>('[data-bank-mode="mute"]')?.click();
    railHost.querySelector<HTMLButtonElement>('[data-bank-mode="mute"]')?.click();
    expect(state.bankLayout.bankMuteMask).toBe(0);
    expect(state.partsState[0].mute).toBe(true);
    expect(railHost.querySelector('[data-bank-mode="edit"]')?.getAttribute('aria-pressed')).toBe('true');
  });

  it('deshabilita borrar cuando está fijada, habilita mover/borrar al desfijar y alterna Fijar/Desfijar banco', () => {
    const { bridge, partList, unpinBtn, state } = mountMixerHarness();

    const firstStrip = () => partList.querySelector<HTMLElement>('.mcx-strip[data-part="0"]')!;
    expect(firstStrip().querySelector<HTMLButtonElement>('[data-act="move"]')?.disabled).toBe(true);
    expect(firstStrip().querySelector<HTMLButtonElement>('[data-act="delete"]')?.disabled).toBe(true);
    expect(unpinBtn.hidden).toBe(false);
    expect(unpinBtn.textContent).toContain('Desfijar banco');

    firstStrip().querySelector<HTMLButtonElement>('[data-act="delete"]')?.click();
    expect(partList.querySelectorAll('.mcx-strip')).toHaveLength(8);

    firstStrip().querySelector<HTMLButtonElement>('[data-act="pin"]')?.click();
    expect(state.bankLayout.pinnedParts.has(0)).toBe(false);
    expect(firstStrip().querySelector<HTMLButtonElement>('[data-act="pin"]')?.getAttribute('aria-pressed')).toBe('false');
    expect(firstStrip().querySelector<HTMLButtonElement>('[data-act="move"]')?.disabled).toBe(false);
    expect(firstStrip().querySelector<HTMLButtonElement>('[data-act="delete"]')?.disabled).toBe(false);

    unpinBtn.click();
    expect(hasPinnedInBank(state.bankLayout, 0)).toBe(false);
    expect(unpinBtn.textContent).toContain('Fijar banco');

    unpinBtn.click();
    expect(areAllPinnedInBank(state.bankLayout, 0)).toBe(true);
    expect(unpinBtn.textContent).toContain('Desfijar banco');

    unpinBtn.click();
    firstStrip().querySelector<HTMLButtonElement>('[data-act="delete"]')?.click();
    expect(partList.querySelectorAll('.mcx-strip')).toHaveLength(7);
    expect(partList.querySelectorAll('.mcx-strip-empty')).toHaveLength(1);
    expect(partList.querySelector('[data-act="add-part"]')?.textContent).toContain('Añadir parte');
    expect(bridge.setParam).toHaveBeenCalledWith(0, 'partEnabled', 0);
  });

  it('no re-solicita estado ni reconstruye el DOM ante applyRemoteState sin cambios y responde al clic en <span> de Desfijar banco', () => {
    const { bridge, railHost, partList, unpinBtn, state } = mountMixerHarness();

    const partBridge = new McxPartEngineBridge({
      partIndex: 0,
      hostBridge: bridge as unknown as McxHostBridge,
      getPartState: () => state.partsState[0],
      getCatalog: () => [],
      getPartPresets: () => undefined,
      onHostStateChanged: () => state.notifyPartMetadataChanged(0),
    });

    const initialName = state.partsState[0].name;
    const bankABtnBefore = railHost.querySelector('[data-bank-idx="0"]');
    const firstStripBefore = partList.querySelector('.mcx-strip[data-part="0"]');

    partBridge.applyRemoteState('structured_rompler', JSON.stringify({ 'mode.drum': 0 }), initialName);
    partBridge.applyRemoteState('structured_rompler', JSON.stringify({ 'mode.drum': 0 }), initialName);

    expect(bridge.requestPartEngineState).not.toHaveBeenCalled();
    expect(railHost.querySelector('[data-bank-idx="0"]')).toBe(bankABtnBefore);
    expect(partList.querySelector('.mcx-strip[data-part="0"]')).toBe(firstStripBefore);

    partBridge.applyRemoteState('structured_rompler', JSON.stringify({ 'mode.drum': 0 }), 'Updated Preset');
    expect(state.partsState[0].name).toBe('Updated Preset');
    expect(bridge.requestPartEngineState).not.toHaveBeenCalled();

    const unpinSpan = unpinBtn.querySelector('span');
    expect(unpinSpan?.textContent).toBe('Desfijar banco');
    unpinSpan?.dispatchEvent(new MouseEvent('click', { bubbles: true, cancelable: true }));
    expect(hasPinnedInBank(state.bankLayout, 0)).toBe(false);
    expect(unpinBtn.textContent).toContain('Fijar banco');
  });
});
