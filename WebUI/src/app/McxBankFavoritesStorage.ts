/**
 * ABDMCX0X -- McxBankFavoritesStorage.ts
 * Manages favorites persistence, import, and export for Bank Manager Slice 2.
 * Supports localStorage and favorites.json disk serialization.
 * Strictly < 120 lines. 0 #hex colors.
 */

import type { BankCatalogState } from '@abdsynths/shared/components/bank/bankCatalogState.js';

export interface FavoritesFilePayload {
  version: number;
  updatedAt: string;
  favorites: string[];
}

export class McxBankFavoritesStorage {
  public static exportFavoritesPayload(state: BankCatalogState): FavoritesFilePayload {
    return {
      version: 1,
      updatedAt: new Date().toISOString(),
      favorites: Array.from(state.favorites),
    };
  }

  public static exportFavoritesJson(state: BankCatalogState): string {
    return JSON.stringify(this.exportFavoritesPayload(state), null, 2);
  }

  public static importFavoritesJson(state: BankCatalogState, rawJson: string): boolean {
    return state.importFavoritesJson(rawJson);
  }

  public static triggerFavoritesDownload(state: BankCatalogState): void {
    if (typeof document === 'undefined') return;
    const jsonStr = this.exportFavoritesJson(state);
    const blob = new Blob([jsonStr], { type: 'application/json' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = 'favorites.json';
    document.body.appendChild(a);
    a.click();
    document.body.removeChild(a);
    URL.revokeObjectURL(url);
  }

  public static openFavoritesUploadDialog(state: BankCatalogState, onLoaded?: () => void): void {
    if (typeof document === 'undefined') return;
    const input = document.createElement('input');
    input.type = 'file';
    input.accept = '.json,application/json';
    input.addEventListener('change', () => {
      const file = input.files?.[0];
      if (!file) return;
      const reader = new FileReader();
      reader.onload = () => {
        if (typeof reader.result === 'string') {
          if (this.importFavoritesJson(state, reader.result)) {
            onLoaded?.();
          }
        }
      };
      reader.readAsText(file);
    });
    input.click();
  }
}
