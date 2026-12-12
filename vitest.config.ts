import { defineConfig } from 'vitest/config';
import path from 'path';

export default defineConfig({
  test: {
    include: ['WebUI/src/**/*.test.ts'],
    environment: 'jsdom',
  },
  resolve: {
    alias: {
      '@abdsynths/bank-manager-workspace': path.resolve(
        __dirname,
        '..',
        'ABDBankManager',
        'packages',
        'workspace',
        'src',
        'index.js'
      ),
    },
  },
});
