/**
 * ABDMCX0X -- McxSongMaskHelpers.ts
 * 64-bit mute mask manipulation and HTML/number formatting helpers for Song Drawer.
 */

import type { McxSceneSlotDto } from '../bridge/McxSongBridge';
import { SLOTS_PER_BANK, type McxBankLayoutData } from './McxBankLayout';

export function escHtml(raw: string): string {
  return String(raw)
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;');
}

export function fmtSigned(n: number): string {
  return n > 0 ? `+${n}` : `${n}`;
}

export function ensureMuteMask64(sc: McxSceneSlotDto): [number, number, number, number] {
  const m64: [number, number, number, number] = Array.isArray(sc.muteMask64)
    ? [
        (sc.muteMask64[0] ?? 0) & 0xFFFF,
        (sc.muteMask64[1] ?? 0) & 0xFFFF,
        (sc.muteMask64[2] ?? 0) & 0xFFFF,
        (sc.muteMask64[3] ?? 0) & 0xFFFF,
      ]
    : [sc.muteMask & 0xFFFF, 0, 0, 0];
  sc.muteMask64 = m64;
  sc.muteMask = m64[0];
  return m64;
}

export function isPartMutedInMask64(mask64: readonly number[], partId: number): boolean {
  if (partId < 0 || partId >= 64) return false;
  return ((mask64[Math.floor(partId / 16)] ?? 0) & (1 << (partId % 16))) !== 0;
}

export function togglePartMutedInMask64(sc: McxSceneSlotDto, partId: number): boolean {
  const m64 = ensureMuteMask64(sc);
  if (partId < 0 || partId >= 64) return false;
  const w = Math.floor(partId / 16);
  const bit = 1 << (partId % 16);
  m64[w] = (m64[w] ^ bit) & 0xFFFF;
  sc.muteMask64 = m64;
  sc.muteMask = m64[0];
  return (m64[w] & bit) !== 0;
}

export function toggleBankMutedInMask64(sc: McxSceneSlotDto, layout: McxBankLayoutData, bankIdx: number): boolean {
  const m64 = ensureMuteMask64(sc);
  const placed = (layout.banks[bankIdx] ?? []).filter((pid): pid is number => pid !== null);
  if (placed.length === 0) return false;
  const nextMute = !placed.every((pid) => isPartMutedInMask64(m64, pid));
  for (const pid of placed) {
    const w = Math.floor(pid / 16);
    const bit = 1 << (pid % 16);
    m64[w] = nextMute ? ((m64[w] | bit) & 0xFFFF) : ((m64[w] & ~bit) & 0xFFFF);
  }
  sc.muteMask64 = m64;
  sc.muteMask = m64[0];
  return nextMute;
}

export function countLayoutMutes(sc: McxSceneSlotDto, layout: McxBankLayoutData): { total: number; muted: number } {
  const m64 = ensureMuteMask64(sc);
  let total = 0;
  let muted = 0;
  for (let b = 0; b < layout.bankCount; ++b) {
    for (let s = 0; s < SLOTS_PER_BANK; ++s) {
      const pid = layout.banks[b]?.[s] ?? null;
      if (pid === null) continue;
      ++total;
      if (isPartMutedInMask64(m64, pid)) ++muted;
    }
  }
  return { total, muted };
}
