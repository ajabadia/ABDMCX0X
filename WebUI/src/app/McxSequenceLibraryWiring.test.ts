/** ABDMCX0X — native IPC + Storage fallback wiring for .abdseq. */
import { describe, expect, it, vi } from 'vitest';
import type { McxHostBridge } from '../bridge/McxHostBridge';
import { nativeSequenceEvents } from '../bridge/McxHostBridgeHelpers';
import type { McxAppState } from './McxAppState';
import { McxSequenceLibrary, type AbdSeqPayload } from './McxSequenceLibrary';
import {
  applySequencePayload, createNativeSequenceFs, createSequenceFs, mountPianoRollSequenceBar,
} from './McxSequenceLibraryWiring';

const payload = (name = 'Lead Melody'): AbdSeqPayload => ({
  formatId: 'abdseq', version: 1, name, bpm: 124, partKind: 'chromatic', bars: 1, ppq: 96,
  notes: [{ midiNote: 60, startTick: 0, durationTicks: 24, velocity: 110 }], savedAt: '2026-01-02T10:00:00.000Z',
});

function memoryStorage(initial: Record<string, string> = {}) {
  const data = new Map(Object.entries(initial));
  return {
    get length() { return data.size; },
    key: (i: number) => [...data.keys()][i] ?? null,
    getItem: (k: string) => data.get(k) ?? null,
    setItem: (k: string, v: string) => { data.set(k, v); },
    removeItem: (k: string) => { data.delete(k); },
  };
}
const bridgeOf = (isNative: boolean, send: (n: any) => void = () => {}) =>
  ({ isNative, sendCommand: (n: any) => send(n) } as unknown as McxHostBridge);
const stateOf = () => ({
  partsState: [{ name: 'Bass', kind: 'chromatic' }], focusedPart: 0,
  refs: { stepStrip: { syncFromSequence: vi.fn() } }, setLcdLine2: vi.fn(),
}) as unknown as McxAppState;
const flushMicrotasks = async () => { await Promise.resolve(); await Promise.resolve(); };

describe('Storage fallback', () => {
  it('saves, lists and loads through the injected Storage', async () => {
    const storage = memoryStorage();
    const lib = new McxSequenceLibrary(createSequenceFs(bridgeOf(false), storage));
    expect((await lib.save(payload())).file).toBe('Sequences/lead-melody.abdseq');
    expect(storage.getItem('abdmcx0x.seq.Sequences/lead-melody.abdseq')).toContain('"abdseq"');
    expect((await lib.refresh()).map((e) => e.slug)).toEqual(['lead-melody']);
    expect((await lib.load('Sequences/lead-melody.abdseq'))?.bpm).toBe(124);
  });
});

describe('native JUCE adapter', () => {
  it('uses sendCommand and the sequence* telemetry bus', async () => {
    nativeSequenceEvents.listeners.clear();
    const commands: any[] = [];
    const json = JSON.stringify(payload('Native Tune'));
    const bridge = bridgeOf(true, (n) => {
      commands.push(n);
      if (n.type === 'listSequences') nativeSequenceEvents.emit({ type: 'sequenceList', catalogJson: '["native-tune"]' });
      else if (n.type === 'saveSequenceFile') nativeSequenceEvents.emit({ type: 'sequenceSaved', ok: true, slug: n.slug });
      else nativeSequenceEvents.emit({ type: 'sequenceLoaded', ok: true, slug: n.slug, content: json });
    });
    const fs = createNativeSequenceFs(bridge);
    expect(await fs.list('Sequences')).toEqual(['Sequences/native-tune.abdseq']);
    await fs.write('Sequences/native-tune.abdseq', json);
    expect(commands[1]).toEqual({ type: 'saveSequenceFile', slug: 'native-tune', content: json });
    expect(await fs.read('Sequences/native-tune.abdseq')).toBe(json);
    expect(commands[2]).toEqual({ type: 'loadSequenceFile', slug: 'native-tune' });
  });

  it('rejects a failed native load', async () => {
    nativeSequenceEvents.listeners.clear();
    const bridge = bridgeOf(true, (n) => nativeSequenceEvents.emit({ type: 'sequenceLoaded', ok: false, slug: n.slug, content: '' }));
    await expect(createNativeSequenceFs(bridge).read('Sequences/missing.abdseq'))
      .rejects.toThrow('sequenceLoadFailed:missing');
  });
});

describe('apply and UI bar', () => {
  it('applies a payload via modal.loadSequence when available and falls back when absent', () => {
    const state = stateOf();
    const bridge = { setPartPattern: vi.fn(), setSequencerBars: vi.fn() } as unknown as McxHostBridge;
    const withMotion = { ...payload(), bars: 4, motion: { cutoff: [{ tick: 0, value: 0.5 }] } };
    const fullModal = { loadSequence: vi.fn(), setBars: vi.fn(), setMode: vi.fn(), setNotes: vi.fn() };
    applySequencePayload(withMotion, 0, state, bridge, fullModal);
    expect(fullModal.loadSequence).toHaveBeenCalledWith(expect.objectContaining({
      bars: 4, ppq: 96, motion: { cutoff: [{ tick: 0, value: 0.5 }] },
    }));
    expect(fullModal.setNotes).not.toHaveBeenCalled();
    expect(bridge.setPartPattern).toHaveBeenCalledWith(0, expect.objectContaining({ bars: 4 }));
    expect((bridge as any).setSequencerBars).toHaveBeenCalledWith(4);
    expect(state.refs.stepStrip?.syncFromSequence).toHaveBeenCalled();

    const fallbackModal = { setBars: vi.fn(), setMode: vi.fn(), setNotes: vi.fn() };
    applySequencePayload(withMotion, 0, state, bridge, fallbackModal);
    expect(fallbackModal.setBars).toHaveBeenCalledWith(4);
    expect(fallbackModal.setMode).toHaveBeenCalledWith('chromatic');
    expect(fallbackModal.setNotes).toHaveBeenCalled();
  });

  it('mounts into mode-bar with Piano Roll styles, i18n, open refresh, custom name save and error handling', async () => {
    const el = document.createElement('div');
    const modeBar = document.createElement('div');
    modeBar.className = 'abd-pianoroll-mode-bar';
    el.appendChild(modeBar);
    const state = stateOf();
    const bridge = { isNative: false, sendCommand: vi.fn(), setPartPattern: vi.fn() } as unknown as McxHostBridge;
    const storage = memoryStorage();
    const modal: any = {
      el, locale: 'es',
      getSequence: () => ({ bars: 2, ppq: 96, mode: 'chromatic', notes: payload().notes, motion: { cutoff: [{ tick: 0, value: 0.6 }] } }),
      loadSequence: vi.fn(),
      render: () => { el.innerHTML = '<div class="abd-pianoroll-mode-bar"></div>'; },
      setLocale: (loc: string) => { modal.locale = loc; modal.render(); },
      open: () => {},
    };
    const handle = mountPianoRollSequenceBar(modal, bridge, state, storage);
    await flushMicrotasks();

    expect(el.querySelector('.abd-pianoroll-mode-bar .abd-seq-lib-bar')).toBe(handle.bar);
    expect(handle.sel.classList.contains('abd-pr-select')).toBe(true);
    expect(handle.bar.querySelectorAll('button.abd-pr-btn')).toHaveLength(2);
    expect(handle.bar.textContent).toContain('PATRONES:');
    expect(handle.bar.textContent).toContain('— Sin patrones —');
    expect((handle.bar.querySelectorAll('button.abd-pr-btn')[0] as HTMLButtonElement).disabled).toBe(true);

    // Save with custom name -> auto-selected in dropdown and preserved in Storage
    handle.nameInput.value = 'Acid Line';
    await handle.save();
    expect(handle.sel.options).toHaveLength(1);
    expect(handle.sel.value).toBe('Sequences/acid-line.abdseq');
    expect(handle.sel.options[0].textContent).toBe('Acid Line · 120 BPM');
    expect(handle.nameInput.value).toBe('');
    expect(handle.statusEl.classList.contains('is-error')).toBe(false);

    // Load calls modal.loadSequence with motion intact
    await handle.load();
    expect(modal.loadSequence).toHaveBeenCalledWith(expect.objectContaining({
      bars: 2, motion: { cutoff: [{ tick: 0, value: 0.6 }] },
    }));

    // render() and setLocale('en') preserve the bar inside .abd-pianoroll-mode-bar and switch language
    modal.render();
    expect(el.querySelector('.abd-pianoroll-mode-bar .abd-seq-lib-bar')).toBe(handle.bar);
    modal.setLocale('en');
    expect(el.querySelector('.abd-pianoroll-mode-bar .abd-seq-lib-bar')).toBe(handle.bar);
    expect(handle.bar.textContent).toContain('PATTERNS:');
    expect(handle.bar.querySelectorAll('button.abd-pr-btn')[0].textContent).toBe('Load');

    // open() refreshes catalog populated outside the bar
    await new McxSequenceLibrary(createSequenceFs(bridgeOf(false), storage)).save(payload('Lead Melody'));
    modal.open();
    await vi.waitFor(() => expect(handle.sel.options).toHaveLength(2));

    // Native write failure shows inline error without throwing
    nativeSequenceEvents.listeners.clear();
    const failBridge = bridgeOf(true, (n) => {
      if (n.type === 'saveSequenceFile') nativeSequenceEvents.emit({ type: 'sequenceSaved', ok: false, slug: n.slug });
      else if (n.type === 'listSequences') nativeSequenceEvents.emit({ type: 'sequenceList', catalogJson: '[]' });
    });
    const failHandle = mountPianoRollSequenceBar({ el: document.createElement('div'), locale: 'es', getSequence: modal.getSequence }, failBridge, state);
    await failHandle.save();
    expect(failHandle.statusEl.classList.contains('is-error')).toBe(true);
    expect(failHandle.statusEl.textContent).toBe('Error al guardar');
  });
});
