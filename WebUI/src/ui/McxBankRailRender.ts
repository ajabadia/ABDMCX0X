/**
 * ABDMCX0X -- McxBankRailRender.ts
 * Markup of the bank rail: header with Q·BAR, mode toolbar and the A..H bank buttons plus Add Bank.
 */

import { t } from '../i18n/mcxI18n';
import {
  BANK_COLOR_VARS,
  BANK_LETTERS,
  countOccupiedInBank,
  getBankName,
  hasAnyBankSoloed,
  isBankMuted,
  isBankSoloed,
  MAX_BANKS,
  type McxBankLayoutData,
  SLOTS_PER_BANK,
} from './McxBankLayout';
import { ICON_PLUS } from './mcxIcons';
import type { McxBankRailMode } from './McxBankRail';
import type { McxPartUiState } from './McxPartState';

export interface McxBankRailRenderOptions {
  layout: McxBankLayoutData;
  parts: McxPartUiState[];
  mode: McxBankRailMode;
  qBarOn: boolean;
  queuedBanks?: ReadonlySet<number>;
}

const supportsNativeFocusGroup = (): boolean =>
  typeof HTMLElement !== 'undefined' && 'focusGroup' in HTMLElement.prototype;

const escHtml = (s: string): string =>
  s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');

export function renderBankRailHtml(opts: McxBankRailRenderOptions): string {
  const { layout, parts, mode, qBarOn, queuedBanks } = opts;

  const headerHtml = `
      <div class="mcx-bank-rail-hdr">
        <span class="mcx-bank-rail-title">${t('mcx.banksTitle')}</span>
        <button type="button" class="mcx-qmute-btn${qBarOn ? ' is-active' : ''}" data-bank-qmute="1"
          aria-pressed="${qBarOn ? 'true' : 'false'}"
          title="Quantize Track &amp; Bank Mute to Bar (Shift+Click for immediate)">Q·BAR</button>
        <span class="mcx-bank-rail-count">${layout.bankCount}/${MAX_BANKS}</span>
      </div>`;

  const modeMeta: Array<{ id: McxBankRailMode; label: string; hint: string }> = [
    { id: 'edit', label: t('mcx.bankModeEdit'), hint: t('mcx.bankModeEditHint') },
    { id: 'mute', label: t('mcx.bankModeMute'), hint: t('mcx.bankModeMuteHint') },
    { id: 'solo', label: t('mcx.bankModeSolo'), hint: t('mcx.bankModeSoloHint') },
  ];
  const hasFocusGroup = supportsNativeFocusGroup();
  const modeBarHtml = `
      <div class="mcx-bank-mode-bar" role="toolbar" focusgroup="toolbar wrap"
        aria-label="${t('mcx.bankRailModeLabel')}" data-rail-mode="${mode}">
        ${modeMeta.map((m) => {
          const isModeActive = mode === m.id;
          const tabindexAttr = hasFocusGroup ? '' : ` tabindex="${isModeActive ? '0' : '-1'}"`;
          return `<button type="button" class="mcx-bank-mode-btn" data-bank-mode="${m.id}"
            aria-pressed="${isModeActive ? 'true' : 'false'}"${tabindexAttr}
            aria-label="${escHtml(m.hint)}" title="${escHtml(m.hint)}">${m.label}</button>`;
        }).join('')}
      </div>`;

  let anyPartSoloGlobal = false;
  for (let b = 0; b < layout.bankCount && !anyPartSoloGlobal; ++b) {
    for (let s = 0; s < SLOTS_PER_BANK; ++s) {
      const pid = layout.banks[b][s];
      if (pid !== null && parts[pid]?.solo) {
        anyPartSoloGlobal = true;
        break;
      }
    }
  }
  const anySoloGlobal = anyPartSoloGlobal || hasAnyBankSoloed(layout);

  const buttonsHtml = Array.from({ length: layout.bankCount }, (_, b) => {
    const isActive = b === layout.activeBank;
    const occupied = countOccupiedInBank(layout, b);
    const bankMuted = isBankMuted(layout, b);
    const bankSoloed = isBankSoloed(layout, b);
    const customName = getBankName(layout, b);
    let childMutedCount = 0;
    let childSoloCount = 0;
    for (let s = 0; s < SLOTS_PER_BANK; ++s) {
      const pid = layout.banks[b][s];
      if (pid === null) continue;
      if (parts[pid]?.mute) ++childMutedCount;
      if (parts[pid]?.solo) ++childSoloCount;
    }
    const anySoloSelfOrChild = bankSoloed || childSoloCount > 0;
    const silencedBySolo = anySoloGlobal && !anySoloSelfOrChild && occupied > 0;
    const letter = BANK_LETTERS[b];

    const flagBadges = [
      bankSoloed
        ? '<span class="mcx-bank-flag is-solo">S</span>'
        : childSoloCount > 0
          ? '<span class="mcx-bank-flag is-solo is-partial">S</span>'
          : '',
      bankMuted
        ? '<span class="mcx-bank-flag is-muted">M</span>'
        : childMutedCount > 0
          ? '<span class="mcx-bank-flag is-muted is-partial">M</span>'
          : '',
    ].filter(Boolean).join('');

    const isMuteQueued = queuedBanks?.has(b) ?? false;
    const btnClasses = [
      'mcx-bank-btn',
      isActive ? 'is-active' : '',
      bankMuted ? 'is-muted' : childMutedCount > 0 ? 'is-muted-partial' : '',
      bankSoloed ? 'is-solo' : childSoloCount > 0 ? 'is-solo-partial' : '',
      silencedBySolo ? 'is-solo-silenced' : '',
      isMuteQueued ? 'is-mute-queued' : '',
    ].filter(Boolean).join(' ');

    const isModePressed = mode === 'mute' ? bankMuted : mode === 'solo' ? bankSoloed : isActive;
    const disabledAttr = mode !== 'edit' && occupied === 0 ? ' disabled' : '';
    const displaySuffix = customName ? ` · ${customName}` : '';
    const modeTitle = mode === 'mute'
      ? `${t('mcx.liveMuteBankHint')} (${letter}${displaySuffix})`
      : mode === 'solo'
        ? `${t('mcx.liveSoloBankHint')} (${letter}${displaySuffix})`
        : `${t('mcx.bankLabel')} ${letter}${displaySuffix} (${occupied}/${SLOTS_PER_BANK})`;
    const modeAriaLabel = mode === 'mute'
      ? `${t('mcx.liveMuteBank')} ${letter}${displaySuffix}`
      : mode === 'solo'
        ? `${t('mcx.liveSoloBank')} ${letter}${displaySuffix}`
        : `${t('mcx.bankLabel')} ${letter}${displaySuffix} (${occupied}/${SLOTS_PER_BANK})`;

    return `
        <div class="mcx-bank-item" style="--bank-color:${BANK_COLOR_VARS[b]}">
          <button type="button" class="${btnClasses}"
            data-bank-idx="${b}"
            aria-pressed="${isModePressed ? 'true' : 'false'}" ${isActive ? 'aria-current="true"' : ''}
            aria-label="${escHtml(modeAriaLabel)}" title="${escHtml(modeTitle)}"${disabledAttr}>
            <span class="mcx-bank-btn-top">
              <span class="mcx-bank-led" aria-hidden="true"></span>
              <span class="mcx-bank-letter">${letter}</span>
            </span>
            ${customName ? `<span class="mcx-bank-name">${escHtml(customName)}</span>` : ''}
            <span class="mcx-bank-meta">
              <span>${occupied}/${SLOTS_PER_BANK}</span>${flagBadges ? `<span class="mcx-bank-flags">${flagBadges}</span>` : ''}
            </span>
            <span class="mcx-bank-activity" aria-hidden="true"><span class="mcx-bank-activity-fill" data-bank-act="${b}"></span></span>
          </button>
        </div>`;
  }).join('');

  const addBtnHtml = mode === 'edit' && layout.bankCount < MAX_BANKS
    ? `<button type="button" class="mcx-bank-add-btn" data-bank-add="1"
          style="--bank-color:${BANK_COLOR_VARS[layout.bankCount]}"
          title="${t('mcx.bankAddTooltip')}" aria-label="${t('mcx.bankAddTooltip')}">
          ${ICON_PLUS}<span>${BANK_LETTERS[layout.bankCount]}</span>
        </button>`
    : '';

  return `${headerHtml}${modeBarHtml}<div class="mcx-bank-rail-list" data-rail-mode="${mode}">${buttonsHtml}${addBtnHtml}</div>`;
}
