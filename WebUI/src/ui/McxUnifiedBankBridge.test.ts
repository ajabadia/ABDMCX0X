// @vitest-environment node
/**
 * ABDMCX0X -- McxUnifiedBankBridge.test.ts
 * Tests Vitest del puente hacia las 16 partes (mocks de McxSoundBankManager).
 * Strictly < 200 lines.
 */

import { describe, expect, it, vi, beforeEach } from 'vitest';
import { createMcxUnifiedBankBridge } from './McxUnifiedBankBridge';

const hoisted = vi.hoisted(() => ({
  mockLoadInstrument: vi.fn(),
  mockAssignWave: vi.fn().mockResolvedValue(true),
  mockEnsureBankLoaded: vi.fn().mockResolvedValue({ isLoaded: true, items: [] }),
}));

vi.mock('../app/McxSoundBankManager', () => ({
  loadInstrumentIntoPart: hoisted.mockLoadInstrument,
  assignWaveIntoPart: hoisted.mockAssignWave,
  ensureBankLoaded: hoisted.mockEnsureBankLoaded,
}));

function makeCtx(partIndex = 0) {
  return {
    partIndex,
    hostBridge: { isNative: false, setParam: vi.fn(), loadBankItemOnDemand: vi.fn(), setPartPresetName: vi.fn(), requestPartEngineState: vi.fn() },
    appState: { partsState: [{ name: '', soundBankId: '', soundBankSlotIndex: 0, soundBankItemIndex: 0, soundBankKind: 'tone', kind: 'chromatic', followTranspose: true, factoryPresetIndex: undefined, categoryId: 0, coverUrl: '', notifyPartMetadataChanged: vi.fn() }], setLcdLine2: vi.fn() },
    getPartState: () => ({ engineTypeIndex: 0 }),
    getPartPresets: () => undefined,
    onHostStateChanged: vi.fn(),
  };
}

describe('McxUnifiedBankBridge', () => {
  beforeEach(() => { vi.clearAllMocks(); });

  it('onLoadSlot llama loadInstrumentIntoPart con el partIndex correcto', async () => {
    const ctx = makeCtx(3);
    const bridge = createMcxUnifiedBankBridge(ctx);
    await bridge.onLoadSlot({ id: 'kit-1', name: 'Drum Kit A', bankSlotKind: 'drum_kit', bankItemIndex: 5 }, 5, { modelId: 'abd-mcx0x', modelName: 'MCX0X' });
    expect(hoisted.mockLoadInstrument).toHaveBeenCalledTimes(1);
    const [, , partIdx, item] = hoisted.mockLoadInstrument.mock.calls[0];
    expect(partIdx).toBe(3);
    expect(item.name).toBe('Drum Kit A');
    expect(item.bankItemIndex).toBe(5);
    expect(ctx.onHostStateChanged).toHaveBeenCalled();
  });

  it('onLoadSlot funciona en todas las 16 partes', async () => {
    for (let part = 0; part < 16; part += 1) {
      const ctx = makeCtx(part);
      const bridge = createMcxUnifiedBankBridge(ctx);
      await bridge.onLoadSlot({ id: `p${part}`, name: `Part ${part}` }, 0, {});
      expect(hoisted.mockLoadInstrument).toHaveBeenCalledWith(
        ctx.hostBridge, ctx.appState, part, expect.objectContaining({ name: `Part ${part}` })
      );
    }
    expect(hoisted.mockLoadInstrument).toHaveBeenCalledTimes(16);
  });

  it('onLoadBank llama ensureBankLoaded con el id del banco', async () => {
    const ctx = makeCtx(0);
    const bridge = createMcxUnifiedBankBridge(ctx);
    hoisted.mockEnsureBankLoaded.mockResolvedValue({ isLoaded: true, items: [] });
    await bridge.onLoadBank({ relPath: 'abd-mcx0x/banks/user/Bank0001.abdbank', name: 'Bank0001' });
    expect(hoisted.mockEnsureBankLoaded).toHaveBeenCalledWith('abd-mcx0x/banks/user/Bank0001.abdbank', ctx.hostBridge, ctx.appState);
  });

  it('onAssignWave delega a assignWaveIntoPart', async () => {
    const ctx = makeCtx(1);
    const bridge = createMcxUnifiedBankBridge(ctx);
    const ok = await bridge.onAssignWave('abd-mcx0x', 3, 'partial_wave', 0);
    expect(ok).toBe(true);
    expect(hoisted.mockAssignWave).toHaveBeenCalledWith(ctx.hostBridge, ctx.appState, 1, 'abd-mcx0x', 3, 'partial_wave', 0);
  });

  it('onLoadBankIntoPart carga el primer instrumento del banco', async () => {
    const ctx = makeCtx(2);
    const bridge = createMcxUnifiedBankBridge(ctx);
    hoisted.mockEnsureBankLoaded.mockResolvedValue({
      isLoaded: true,
      items: [{ id: 'inst-1', name: 'First Inst', itemType: 1 }, { id: 'inst-2', name: 'Second Inst', itemType: 1 }],
    });
    await bridge.onLoadBankIntoPart({ id: 'bank-1', name: 'Bank 1' }, 0);
    const [, , partIdx, item] = hoisted.mockLoadInstrument.mock.calls[0];
    expect(partIdx).toBe(2);
    expect(item.name).toBe('First Inst');
  });
});
