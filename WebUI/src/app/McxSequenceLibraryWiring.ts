/** ABDMCX0X — .abdseq disk/storage adapter and compact Piano Roll SEQ LIB bar. */
import type { McxHostBridge } from '../bridge/McxHostBridge';
import { nativeSequenceEvents } from '../bridge/McxHostBridgeHelpers';
import type { McxAppState } from './McxAppState';
import {
  createStorageSequenceFs, McxSequenceLibrary, sanitizeMotion, validateSequencePayload,
  type AbdSeqPayload, type PartKind, type SequenceEntry, type SequenceFsAdapter,
} from './McxSequenceLibrary';
import { loadMidiBytesIntoPart } from './McxBankSeqActions';
import {
  createSequenceBarDom, flashBarStatus, getSeqBarI18n, renderBarOptions, setBarLocale,
} from './McxSequenceLibraryBar';

type StorageLike = Pick<Storage, 'length' | 'key' | 'getItem' | 'setItem' | 'removeItem'>;
type SequenceModal = {
  el?: HTMLElement | null;
  locale?: string;
  open?: () => void;
  render?: () => void;
  loadSequence?: (seq: any) => void;
  getSequence?: () => any;
  setBars?: (bars: number) => void;
  setNotes?: (notes: any[]) => void;
  setMode?: (mode: string) => void;
  setLocale?: (locale: string) => void;
};

const slugOf = (file: string): string => file.replace(/\.abdseq$/i, '').split(/[\\/]/).pop() ?? file;
const fileOf = (slug: string): string => `Sequences/${slug}.abdseq`;

/** Native adapter: sendCommand out, sequence* telemetry back through the compact bus. */
export function createNativeSequenceFs(bridge: McxHostBridge): SequenceFsAdapter {
  const waiters = new Map<string, (ev: any) => void>();
  nativeSequenceEvents.on((ev) => {
    const key = ev.type === 'sequenceList' ? ev.type : `${ev.type}:${ev.slug}`;
    const done = waiters.get(key);
    if (done) { waiters.delete(key); done(ev); }
  });
  const wait = <T>(key: string): Promise<T> => new Promise((resolve) => {
    const done = (ev: T): void => { waiters.delete(key); clearTimeout(timer); resolve(ev); };
    const timer = setTimeout(() => { waiters.delete(key); resolve(null as T); }, 2500);
    waiters.set(key, done as (ev: any) => void);
  });
  const send = (msg: Record<string, unknown>): void => bridge.sendCommand(msg, { type: 'SEQUENCE_NOOP' });
  return {
    async list() {
      const pending = wait<{ catalogJson?: string }>('sequenceList');
      send({ type: 'listSequences' });
      const ev = await pending;
      try {
        const parsed: unknown = JSON.parse(ev?.catalogJson ?? '[]');
        return Array.isArray(parsed) ? parsed.map((s) => fileOf(String(s))) : [];
      } catch { return []; }
    },
    async read(file) {
      const slug = slugOf(file);
      const pending = wait<{ ok: boolean; content: string }>(`sequenceLoaded:${slug}`);
      send({ type: 'loadSequenceFile', slug });
      const ev = await pending;
      if (!ev?.ok) throw new Error(`sequenceLoadFailed:${slug}`);
      return ev.content;
    },
    async write(file, text) {
      const slug = slugOf(file);
      const pending = wait<{ ok: boolean }>(`sequenceSaved:${slug}`);
      send({ type: 'saveSequenceFile', slug, content: text });
      const ev = await pending;
      if (!ev?.ok) throw new Error(`sequenceSaveFailed:${slug}`);
    },
  };
}

/** Browser/WASM uses Storage; native uses JUCE IPC. */
export function createSequenceFs(bridge: McxHostBridge, storage?: StorageLike): SequenceFsAdapter {
  if (bridge.isNative) return createNativeSequenceFs(bridge);
  const fallback: StorageLike = storage ?? (typeof localStorage !== 'undefined' ? localStorage : {
    length: 0, key: () => null, getItem: () => null, setItem: () => {}, removeItem: () => {},
  });
  return createStorageSequenceFs(fallback);
}

/** Applies a loaded payload to the active part, host pattern and open editors. */
export function applySequencePayload(payload: AbdSeqPayload, partIdx: number, state: McxAppState,
  bridge: McxHostBridge, modal?: SequenceModal): void {
  const mode: 'chromatic' | 'drum' = payload.partKind === 'drum' ? 'drum' : 'chromatic';
  const motion: Record<string, { tick: number; value: number }[]> = {};
  if (payload.motion) {
    for (const [k, pts] of Object.entries(payload.motion)) motion[k] = pts.map((p) => ({ ...p }));
  }
  const seq = { bars: payload.bars, ppq: payload.ppq, mode, notes: payload.notes.map((n) => ({ ...n })), motion };
  const ps = state.partsState[partIdx];
  if (ps) ps.sequence = seq as any;
  bridge.setPartPattern(partIdx, seq);
  (bridge as any).setSequencerBars?.(seq.bars);
  state.refs.stepStrip?.syncFromSequence(partIdx, seq);
  if (typeof modal?.loadSequence === 'function') modal.loadSequence(seq);
  else { modal?.setBars?.(seq.bars); modal?.setMode?.(seq.mode); modal?.setNotes?.(seq.notes); }
  state.setLcdLine2(`P${String(partIdx + 1).padStart(2, '0')} SEQ LOAD: ${seq.notes.length} NOTAS`);
}

export function sequenceToPayload(seq: any, name = 'Sequence', bpm = 120): AbdSeqPayload | null {
  const notes = Array.isArray(seq?.notes) ? seq.notes : [];
  const kind: PartKind = seq?.mode === 'drum' ? 'drum' : 'chromatic';
  const motion = sanitizeMotion(seq?.motion);
  return {
    formatId: 'abdseq', version: 1, name: String(name || 'Sequence').slice(0, 64),
    bpm: Math.max(40, Math.min(240, Math.round(Number(bpm) || 120))), partKind: kind,
    bars: Math.max(1, Math.min(32, Math.round(Number(seq?.bars) || 1))),
    ppq: Number(seq?.ppq) === 480 ? 480 : 96,
    notes: notes.map((n: any) => ({
      midiNote: Math.round(Number(n.midiNote) || 0), startTick: Math.max(0, Math.round(Number(n.startTick) || 0)),
      durationTicks: Math.max(1, Math.round(Number(n.durationTicks) || 1)), velocity: Math.max(1, Math.min(127, Math.round(Number(n.velocity) || 100))),
    })),
    ...(motion ? { motion } : {}),
    savedAt: new Date().toISOString(),
  };
}

/** Mounts the integrated pattern library bar into the Piano Roll top mode bar. */
export function mountPianoRollSequenceBar(modal: SequenceModal, bridge: McxHostBridge,
  state: McxAppState, storage?: StorageLike) {
  const lib = new McxSequenceLibrary(createSequenceFs(bridge, storage));
  const onImportFile = async (file: File): Promise<void> => {
    try {
      if (file.name.toLowerCase().endsWith('.abdseq')) {
        const res = validateSequencePayload(JSON.parse(await file.text()));
        if (res.ok && res.payload) applySequencePayload(res.payload, state.focusedPart, state, bridge, modal);
      } else {
        loadMidiBytesIntoPart(new Uint8Array(await file.arrayBuffer()), file.name.replace(/\.(midi?|abdseq)$/i, ''), state.focusedPart, state, bridge);
      }
    } catch { flashBarStatus(ui, getSeqBarI18n(ui.locale).errLoad, true); }
  };
  const ui = createSequenceBarDom(modal.locale, () => { void load(); }, () => { void save(); }, (f) => { void onImportFile(f); });
  const { bar, sel, nameInput, statusEl } = ui;
  const attach = (): void => {
    const host = modal.el?.querySelector?.('.abd-pianoroll-mode-bar')
      ?? modal.el?.querySelector?.('.abd-pianoroll-head') ?? modal.el;
    if (host && bar.parentElement !== host) host.appendChild?.(bar);
  };
  attach();
  let entries: SequenceEntry[] = [];
  const refresh = async (selectFile?: string): Promise<void> => {
    try {
      entries = await lib.refresh();
      renderBarOptions(ui, entries, selectFile ?? sel.value);
    } catch {
      renderBarOptions(ui, entries, selectFile ?? sel.value);
    }
  };
  if (typeof modal.render === 'function') {
    const origRender = modal.render.bind(modal);
    modal.render = () => { origRender(); attach(); };
  }
  if (typeof modal.setLocale === 'function') {
    const origSetLocale = modal.setLocale.bind(modal);
    modal.setLocale = (loc: string) => {
      origSetLocale(loc); setBarLocale(ui, loc); renderBarOptions(ui, entries, sel.value); attach();
    };
  }
  if (typeof modal.open === 'function') {
    const origOpen = modal.open.bind(modal);
    modal.open = () => { origOpen(); void refresh(); };
  }
  const load = async (): Promise<void> => {
    if (!sel.value) return;
    const t = getSeqBarI18n(ui.locale);
    try {
      const payload = await lib.load(sel.value);
      if (!payload) { flashBarStatus(ui, t.errLoad, true); state.setLcdLine2('SEQ LOAD ERROR'); return; }
      applySequencePayload(payload, state.focusedPart, state, bridge, modal);
      flashBarStatus(ui, t.loaded(payload.notes.length));
    } catch {
      flashBarStatus(ui, t.errLoad, true); state.setLcdLine2('SEQ LOAD ERROR');
    }
  };
  const save = async (): Promise<void> => {
    const t = getSeqBarI18n(ui.locale);
    try {
      const seq = modal.getSequence?.() ?? state.partsState[state.focusedPart]?.sequence;
      const chosenName = nameInput.value.trim() || state.partsState[state.focusedPart]?.name || 'Pattern';
      const payload = sequenceToPayload(seq, chosenName, state.globalSettings?.standaloneBpm ?? 120);
      if (!payload) return;
      const res = await lib.save(payload);
      if (!res.ok) {
        flashBarStatus(ui, t.errSave, true);
        state.setLcdLine2(`SEQ SAVE ERROR: ${res.errors.join(',')}`);
        return;
      }
      nameInput.value = '';
      await refresh(res.file);
      flashBarStatus(ui, t.saved(payload.name));
      state.setLcdLine2(`SEQ SAVED: ${res.file ?? ''}`);
    } catch {
      flashBarStatus(ui, t.errSave, true); state.setLcdLine2('SEQ SAVE ERROR');
    }
  };
  void refresh();
  return { bar, sel, lib, entries: () => entries, refresh, load, save, nameInput, statusEl };
}
