/**
 * ABDMCX0X -- McxBankDrag.ts
 * Part drag payload shared by the bank rail and the mixer strips, plus the rail's drop-target wiring.
 */

export interface DragPartPayload { fromBank: number; fromSlot: number; }
let activeDragPayload: DragPartPayload | null = null;

export function setActivePartDrag(payload: DragPartPayload | null): void {
  activeDragPayload = payload;
}

export function hasActivePartDrag(ev?: DragEvent): boolean {
  if (activeDragPayload !== null) return true;
  return Boolean(ev?.dataTransfer?.types?.includes('application/x-mcx-part'));
}

export function readPartDragPayload(ev: DragEvent): DragPartPayload | null {
  try {
    const raw = ev.dataTransfer?.getData('application/x-mcx-part');
    if (raw) {
      const parsed = JSON.parse(raw);
      if (typeof parsed?.fromBank === 'number' && typeof parsed?.fromSlot === 'number') {
        return { fromBank: parsed.fromBank, fromSlot: parsed.fromSlot };
      }
    }
  } catch { /* ignore */ }
  return activeDragPayload;
}

const DROP_TARGET = '[data-bank-idx], [data-bank-add]';

const dropTargetOf = (ev: DragEvent): HTMLElement | null =>
  (ev.target as HTMLElement).closest<HTMLElement>(DROP_TARGET);

export function bindBankRailDrag(
  hostEl: HTMLElement,
  getBankCount: () => number,
  onDropPartOnBank: (fromBank: number, fromSlot: number, targetBank: number) => void,
): void {
  hostEl.addEventListener('dragover', (ev) => {
    const target = dropTargetOf(ev);
    if (!target || !hasActivePartDrag(ev)) return;
    ev.preventDefault();
    if (ev.dataTransfer) ev.dataTransfer.dropEffect = 'move';
    target.classList.add('is-drop-target');
  });

  hostEl.addEventListener('dragleave', (ev) => {
    const target = dropTargetOf(ev);
    if (target) target.classList.remove('is-drop-target');
  });

  hostEl.addEventListener('drop', (ev) => {
    const target = dropTargetOf(ev);
    if (!target) return;
    target.classList.remove('is-drop-target');
    const payload = readPartDragPayload(ev);
    if (!payload) return;
    ev.preventDefault();
    const targetBank = target.hasAttribute('data-bank-add') ? getBankCount() : Number(target.dataset.bankIdx);
    setActivePartDrag(null);
    onDropPartOnBank(payload.fromBank, payload.fromSlot, targetBank);
  });
}
