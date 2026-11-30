#!/usr/bin/env node
/**
 * ABDMCX0X — Scripts/sync_abdbank.mjs
 * Materializes ABDBankManager/WebUI into WebUI/abdbank/ with flattened vendor/ and public/
 * so Vite dev, WebUI/dist, and native WebView2 resolve ./dexie, ./jszip.mjs, ./FileSaver.mjs identically.
 * Strictly < 90 lines.
 */

import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const __filename = fileURLToPath(import.meta.url);
const __dirname = path.dirname(__filename);
const rootDir = path.resolve(__dirname, '..');
const destDir = path.join(rootDir, 'WebUI', 'abdbank');

const candidates = [
  path.resolve(rootDir, '..', 'ABDBankManager', 'WebUI'),
  path.resolve(rootDir, '..', 'ABDMS2000', 'WebUI', 'abdbank'),
];

const sourceDir = candidates.find((d) => fs.existsSync(path.join(d, 'root.html')));

if (!sourceDir) {
  if (fs.existsSync(path.join(destDir, 'root.html'))) {
    console.log('OK - ABDBankManager source not found; keeping existing WebUI/abdbank.');
    process.exit(0);
  }
  console.error('[ERROR] Neither ABDBankManager/WebUI nor ABDMS2000/WebUI/abdbank contains root.html');
  process.exit(1);
}

function copyTree(src, dst) {
  if (!fs.existsSync(src)) return;
  const st = fs.statSync(src);
  if (st.isFile()) {
    fs.mkdirSync(path.dirname(dst), { recursive: true });
    fs.copyFileSync(src, dst);
    return;
  }
  fs.cpSync(src, dst, { recursive: true, dereference: true });
}

function flattenDirChildren(srcDir, dstRoot) {
  if (!fs.existsSync(srcDir)) return;
  for (const entry of fs.readdirSync(srcDir, { withFileTypes: true })) {
    copyTree(path.join(srcDir, entry.name), path.join(dstRoot, entry.name));
  }
}

fs.rmSync(destDir, { recursive: true, force: true });
fs.mkdirSync(destDir, { recursive: true });

flattenDirChildren(path.join(sourceDir, 'vendor'), destDir);
flattenDirChildren(path.join(sourceDir, 'public'), destDir);
copyTree(path.join(sourceDir, 'src'), path.join(destDir, 'src'));
copyTree(path.join(sourceDir, 'root.html'), path.join(destDir, 'root.html'));
if (fs.existsSync(path.join(sourceDir, 'index.html'))) {
  copyTree(path.join(sourceDir, 'index.html'), path.join(destDir, 'index.html'));
}

console.log(`Synced ABDBankManager WebUI (${path.relative(rootDir, sourceDir)}) -> WebUI/abdbank/`);
