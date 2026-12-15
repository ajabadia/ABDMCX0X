/**
 * ABDMCX0X -- ThemeManager.ts
 * Thin adapter over @abdsynths/shared ThemeManager + THEME_FAMILIES (11 families x L/D).
 * Strict line limit: < 200 lines. 0 #hex colors.
 */

import {
  ThemeManager as SharedThemeManager,
  createThemeManager,
  THEME_FAMILIES as SHARED_THEME_FAMILIES,
  type ThemeFamilySpec,
} from '@abdsynths/shared/components';

export type ColorSchemeMode = 'light' | 'dark';

export type ThemeFamilyKey = string;

export interface ThemeFamilyMeta {
  key: ThemeFamilyKey;
  label: string;
  darkTheme: string;
  lightTheme: string;
}

const toLocalMeta = (f: ThemeFamilySpec): ThemeFamilyMeta => ({
  key: f.family,
  label: f.label,
  darkTheme: f.darkId,
  lightTheme: f.lightTheme,
});

export const THEME_FAMILIES: readonly ThemeFamilyMeta[] = Object.freeze(
  SHARED_THEME_FAMILIES.map(toLocalMeta),
);

export class ThemeManager {
  private mgr: ReturnType<typeof createThemeManager>;

  constructor(opts: { defaultFamily?: ThemeFamilyKey } = {}) {
    this.mgr = createThemeManager({
      familyStorageKey: 'abdmcx0x.themeFamily',
      schemeStorageKey: 'color-scheme',
      defaultFamily: opts.defaultFamily,
    });
  }

  public onChange(cb: (family: ThemeFamilyKey, scheme: ColorSchemeMode, themeId: string) => void): () => void {
    return this.mgr.onChange((fam, scheme, themeId) => cb(String(fam), scheme as ColorSchemeMode, themeId));
  }

  public getFamily(): ThemeFamilyKey { return String(this.mgr.getFamily()); }
  public getFamilyMeta(): ThemeFamilyMeta {
    return toLocalMeta(this.mgr.getFamilyMeta());
  }
  public getSystemScheme(): ColorSchemeMode { return this.mgr.getSystemScheme() as ColorSchemeMode; }
  public getRenderedScheme(): ColorSchemeMode { return this.mgr.getRenderedScheme() as ColorSchemeMode; }
  public setScheme(target: ColorSchemeMode): void { this.mgr.setScheme(target); }
  public toggleScheme(): ColorSchemeMode { return this.mgr.toggleScheme() as ColorSchemeMode; }
  public setFamily(key: ThemeFamilyKey): void { this.mgr.setFamily(key); }
  public apply(explicitScheme?: ColorSchemeMode): void { this.mgr.apply(explicitScheme); }
  public destroy(): void { this.mgr.destroy?.(); }
}
