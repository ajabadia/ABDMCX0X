/**
 * ABDMCX0X -- McxMidiFxWiring.test.ts
 * Verifies per-part MIDI FX modal wiring and Chase parameter forwarding to la50_synth.
 */

import { beforeEach, describe, expect, it, vi } from 'vitest';
import { createDefaultPartState } from '../ui/McxPartState';
import { mountMidiFxWiring } from './McxMidiFxWiring';

function installDialogPolyfill() {
  if (!HTMLDialogElement.prototype.show) {
    HTMLDialogElement.prototype.show = function () { this.setAttribute('open', ''); };
    HTMLDialogElement.prototype.showModal = function () { this.setAttribute('open', ''); };
    HTMLDialogElement.prototype.close = function () { this.removeAttribute('open'); this.dispatchEvent(new Event('close')); };
  }
}

describe('ABDMCX0X McxMidiFxWiring', () => {
  beforeEach(() => {
    document.body.innerHTML = '';
    installDialogPolyfill();
  });

  it('reenvía chaseSwitch/chaseMode/chaseTime/chaseLevel a la50_synth y ejecuta Chase genérico en otros motores', () => {
    vi.useFakeTimers();
    const partsState = [createDefaultPartState(0), createDefaultPartState(1)];
    partsState[0].engineTypeId = 'la50_synth';
    partsState[0].engineTypeIndex = 2;
    partsState[1].engineTypeId = 'tb303_synth';
    partsState[1].engineTypeIndex = 5;

    const part0Bridge = {
      setParam: vi.fn(),
      getParam: vi.fn((k: string) => (k === 'chaseTime' ? 22 : 0)),
      getDescriptor: () => ({ typeId: 'la50_synth' }),
    };

    const bridge = {
      noteOn: vi.fn(),
      noteOff: vi.fn(),
      setEngineParam: vi.fn(),
    };

    const state = {
      focusedPart: 0,
      partsState,
      globalSettings: { standaloneBpm: 120 },
      setLcdLine2: vi.fn(),
      refs: {
        synthModal: { getPartBridge: vi.fn((p: number) => (p === 0 ? part0Bridge : undefined)) },
      },
    };

    const wiring = mountMidiFxWiring(bridge as never, state as never);
    const modalBridge = wiring.chain.createModalBridge(0);

    modalBridge.setParam('chaseSwitch', 1);
    modalBridge.setParam('chaseMode', 2);
    modalBridge.setParam('chaseTime', 16);
    modalBridge.setParam('chaseLevel', 70);

    expect(part0Bridge.setParam).toHaveBeenCalledWith('chaseSwitch', 1);
    expect(part0Bridge.setParam).toHaveBeenCalledWith('chaseMode', 2);
    expect(part0Bridge.setParam).toHaveBeenCalledWith('chaseTime', 16);
    expect(part0Bridge.setParam).toHaveBeenCalledWith('chaseLevel', 70);
    expect(modalBridge.getParam('chaseTime')).toBe(22);

    // la50_synth part must NOT double-trigger noteOn from JS Chase
    wiring.noteOn(0, 60, 0.8);
    vi.advanceTimersByTime(1000);
    expect(bridge.noteOn).toHaveBeenCalledTimes(1);

    // Non-la50_synth part (TB-303) DOES get generic Chase echo from JS
    wiring.chain.setParam(1, 'chaseSwitch', 1);
    wiring.chain.setParam(1, 'chaseTime', 8);
    wiring.chain.setParam(1, 'chaseLevel', 70);
    wiring.noteOn(1, 48, 0.85);
    vi.advanceTimersByTime(1000);
    expect(bridge.noteOn).toHaveBeenCalledTimes(3); // 1 original + 1 Chase echo on part 1

    wiring.destroy();
    vi.useRealTimers();
  });
});
