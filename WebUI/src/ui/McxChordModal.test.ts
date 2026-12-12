import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
import { McxChordModal } from './McxChordModal';
import { McxAppState } from '../app/McxAppState';
import type { McxHostBridge } from '../bridge/McxHostBridge';

function makeBridge(): McxHostBridge {
  return {
    isNative: false,
    enableAudio: vi.fn().mockResolvedValue(true),
    noteOn: vi.fn(),
    noteOff: vi.fn(),
    sendCommand: vi.fn(),
    setPartPattern: vi.fn(),
    loadLocalSettingsFallback: () => ({ workingDirectory: '', maxPolyphony: 64, masterTuneHz: 440, standaloneBpm: 120 }),
    loadLocalBankLayoutFallback: () => null,
    setBankLayout: vi.fn(),
    onNoteEvent: () => () => {},
  } as unknown as McxHostBridge;
}

describe('McxChordModal (Chord Performer & Memory)', () => {
  const openDesc = Object.getOwnPropertyDescriptor(HTMLDialogElement.prototype, 'open');

  beforeEach(() => {
    Object.defineProperty(HTMLDialogElement.prototype, 'open', {
      get(this: HTMLDialogElement) { return this.hasAttribute('open'); },
      set(this: HTMLDialogElement, v: boolean) { if (v) this.setAttribute('open', ''); else this.removeAttribute('open'); },
      configurable: true,
    });
    HTMLDialogElement.prototype.show = vi.fn(function (this: HTMLDialogElement) { this.setAttribute('open', ''); });
    HTMLDialogElement.prototype.close = vi.fn(function (this: HTMLDialogElement) { this.removeAttribute('open'); });
    document.body.innerHTML = '';
  });

  afterEach(() => {
    if (openDesc) Object.defineProperty(HTMLDialogElement.prototype, 'open', openDesc);
  });

  it('initializes hidden, opens, renders 16 pads, and triggers chord notes on pointerdown', () => {
    const bridge = makeBridge();
    const state = new McxAppState(bridge);
    const modal = new McxChordModal({ bridge, state });

    expect(modal.isOpen()).toBe(false);

    modal.open(0);
    expect(modal.isOpen()).toBe(true);

    const pads = document.querySelectorAll('.mcx-chord-pad-btn');
    expect(pads).toHaveLength(16);
    expect(pads[0].textContent).toContain('C4 Maj7');

    const pad0 = pads[0] as HTMLElement;
    pad0.dispatchEvent(new Event('pointerdown'));
    expect(pad0.classList.contains('is-active')).toBe(true);

    pad0.dispatchEvent(new Event('pointerup'));
    modal.close();
    expect(modal.isOpen()).toBe(false);
  });

  it('switches to Chord / PolyChord tab, toggles POLY CHORD ON, and expands notes via shared ChordModal', () => {
    const bridge = makeBridge();
    const state = new McxAppState(bridge);
    const modal = new McxChordModal({ bridge, state });
    modal.open(0);

    const polyTabBtn = document.querySelector<HTMLElement>('[data-mcx-chord-tab="poly"]');
    polyTabBtn?.click();
    expect(document.querySelector<HTMLElement>('.mcx-chord-poly-host')?.hasAttribute('hidden')).toBe(false);

    document.querySelector<HTMLElement>('[data-chord-tab="poly"]')?.click();
    document.querySelector<HTMLElement>('[data-act="toggle-poly"]')?.click();
    expect(modal.expandNoteOn(0, 60)).toEqual([60, 64, 67]);
    expect(modal.expandNoteOff(0, 60)).toEqual([60, 64, 67]);
    modal.destroy();
  });
});
