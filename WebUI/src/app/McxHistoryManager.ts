/**
 * ABDMCX0X -- McxHistoryManager.ts
 * Thin adapter over @abdsynths/shared/utils HistoryManager (Undo/Redo + Compare A/B).
 * Strict line limit: < 200 lines.
 */

import {
  createHistoryManager as createSharedHistoryManager,
  type HistoryManager as SharedHistoryManager,
  type HistoryStatus,
} from '@abdsynths/shared/utils';

export type { HistoryStatus };
export type HistoryOptions<T> = {
  maxSteps?: number; coalesceMs?: number;
  serialize?: (s: T) => string; deserialize?: (raw: string) => T;
};

export interface HistoryResult<T> { state: T; label: string }
export interface CompareResult<T> { mode: 'A' | 'B'; state: T }

export class McxHistoryManager<T = unknown> {
  private readonly mgr: SharedHistoryManager<T>;

  constructor(opts: HistoryOptions<T> = {}) {
    this.mgr = createSharedHistoryManager<T>(opts);
  }

  init(initialState: T, opts?: { resetBaseline?: boolean }): void {
    this.mgr.init(initialState, opts);
  }

  push(nextState: T, label = 'change', meta?: { coalesceKey?: string; nowMs?: number }): boolean {
    return this.mgr.push(nextState, label, meta ?? {});
  }

  undo(): HistoryResult<T> | null { return this.mgr.undo(); }
  redo(): HistoryResult<T> | null { return this.mgr.redo(); }

  captureCompareBaseline(state: T): void { this.mgr.captureCompareBaseline(state); }

  toggleCompare(currentState: T): CompareResult<T> | null { return this.mgr.toggleCompare(currentState); }

  getStatus(): HistoryStatus { return this.mgr.getStatus(); }

  clear(): void { this.mgr.clear(); }

  onChange(cb: (status: HistoryStatus) => void): () => void {
    return this.mgr.onChange(cb);
  }
}

export function createHistoryManager<T = unknown>(opts: HistoryOptions<T> = {}): McxHistoryManager<T> {
  return new McxHistoryManager<T>(opts);
}
