/**
 * ABDMCX0X -- McxWavExporter.ts
 * Thin adapter over @abdsynths/shared/utils WavCodec encodeWav (16-bit stereo PCM).
 * Browser file download helper kept local. < 200 lines.
 */

import type { McxHostBridge } from '../bridge/McxHostBridge';
import { encodeWav } from '@abdsynths/shared/utils';

export function encodeStereoWavPcm16(left: Float32Array, right: Float32Array, sampleRate = 44100): Uint8Array {
  const n = Math.max(0, Math.min(left.length, right?.length ?? left.length));
  const sr = Math.max(8000, Math.min(192000, Math.round(sampleRate || 44100)));
  // shared encodeWav uses *32768 for negatives and *32767 for positives; we want *32767 for both.
  // Pre-scale negatives by 32767/32768 so shared's *32768 yields *32767 after clamping.
  const negScale = 32767 / 32768;
  const adjL = new Float32Array(n);
  const adjR = new Float32Array(n);
  for (let i = 0; i < n; i++) {
    const clampNeg = (v: number) => Math.max(v, -1);
    const clampPos = (v: number) => Math.min(v, 1);
    adjL[i] = left[i] < 0 ? clampNeg(left[i]) * negScale : clampPos(left[i]);
    adjR[i] = right[i] < 0 ? clampNeg(right[i]) * negScale : clampPos(right[i]);
  }
  const buf = encodeWav({ channels: [adjL, adjR], sampleRate: sr, bitDepth: 16 });
  return new Uint8Array(buf);
}

export function triggerBrowserDownload(bytes: Uint8Array, filename: string, mime = 'application/octet-stream'): void {
  const blob = new Blob([bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + bytes.byteLength) as ArrayBuffer], { type: mime });
  const url = URL.createObjectURL(blob);
  const a = document.createElement('a');
  a.href = url; a.download = filename;
  document.body.appendChild(a); a.click(); a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}

export function saveOrDownloadExportFile(
  bridge: McxHostBridge,
  bytes: Uint8Array,
  kind: 'midi' | 'wav',
  extension: 'mid' | 'wav',
  filename: string,
): void {
  if (bridge.isNative) bridge.saveExportFileBase64(kind, extension, bytes);
  else triggerBrowserDownload(bytes, filename, extension === 'mid' ? 'audio/midi' : 'audio/wav');
}
