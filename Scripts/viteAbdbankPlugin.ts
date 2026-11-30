/**
 * ABDMCX0X -- Scripts/viteAbdbankPlugin.ts
 * Serves WebUI/abdbank at /abdbank in Vite dev and copies it to WebUI/dist/abdbank on build.
 * Strictly < 70 lines.
 */

import fs from 'node:fs';
import path from 'node:path';
import type { Plugin } from 'vite';

const MIME: Record<string, string> = {
  '.html': 'text/html; charset=utf-8',
  '.htm': 'text/html; charset=utf-8',
  '.js': 'text/javascript; charset=utf-8',
  '.mjs': 'text/javascript; charset=utf-8',
  '.css': 'text/css; charset=utf-8',
  '.json': 'application/json; charset=utf-8',
  '.svg': 'image/svg+xml',
  '.png': 'image/png',
  '.webp': 'image/webp',
  '.jpg': 'image/jpeg',
  '.woff2': 'font/woff2',
};

function serveStaticDir(prefix: string, rootDir: string, url: string | undefined, res: any, next: () => void): boolean {
  if (!fs.existsSync(rootDir)) return false;
  const relRaw = (url || '/').split('?')[0].split('#')[0];
  let rel = '';
  try { rel = decodeURIComponent(relRaw); } catch { return false; }
  rel = rel.replace(/^\/+/, '');
  if (!rel) rel = 'root.html';
  if (rel.includes('\0') || rel.split(/[/\\]/).includes('..')) return false;
  let fp = path.resolve(rootDir, rel);
  if (fp !== rootDir && !fp.startsWith(rootDir + path.sep)) return false;
  if (fs.existsSync(fp) && fs.statSync(fp).isDirectory()) fp = path.join(fp, 'root.html');
  if (!fs.existsSync(fp) || !fs.statSync(fp).isFile()) return false;
  const ext = path.extname(fp).toLowerCase();
  res.setHeader('Content-Type', MIME[ext] || 'application/octet-stream');
  fs.createReadStream(fp).pipe(res);
  return true;
}

export function createAbdbankVitePlugin(projectRoot: string): Plugin {
  const abdbankDir = path.resolve(projectRoot, 'WebUI', 'abdbank');
  const distAbdbankDir = path.resolve(projectRoot, 'WebUI', 'dist', 'abdbank');
  return {
    name: 'serve-and-copy-abdbank',
    configureServer(server) {
      server.middlewares.use('/abdbank', (req, res, next) => {
        if (!serveStaticDir('/abdbank', abdbankDir, req.url, res, next)) next();
      });
      server.middlewares.use('/images', (req, res, next) => {
        if (!serveStaticDir('/images', path.join(abdbankDir, 'images'), req.url, res, next)) next();
      });
    },
    closeBundle() {
      if (!fs.existsSync(abdbankDir)) return;
      fs.rmSync(distAbdbankDir, { recursive: true, force: true });
      fs.cpSync(abdbankDir, distAbdbankDir, { recursive: true, dereference: true });
    },
  };
}
