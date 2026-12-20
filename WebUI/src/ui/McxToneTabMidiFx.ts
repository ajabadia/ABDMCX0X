import { t } from '../i18n/mcxI18n';

const LAUNCH_SVG = `<svg width="9" height="9" viewBox="0 0 12 12" aria-hidden="true"><path d="M3 9L9 3M4.5 3H9V7.5" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"/></svg>`;

export function buildMidiFxTabHtml(): string {
  return `
    <div class="mcx-midifx-grid">
      <section class="mcx-module-card mcx-card-seq-links" title="${t('mcx.midiCard1Title')}">
        <div class="mcx-module-head">
          <span class="mcx-module-title">${t('mcx.midiCard1Head')}</span>
          <span class="mcx-module-badge">IN/SEQ</span>
        </div>
        <div class="mcx-module-body mcx-stack-col mcx-midifx-card-body">
          <div class="mcx-midifx-card-main">
            <span class="mcx-midifx-summary" id="mcx-midifx-seq-summary">${t('mcx.midiSeqSummaryDefault')}</span>
            <div class="mcx-midifx-grid-2">
              <button type="button" class="abd-kit-btn mcx-midifx-action-btn" data-act="open-seq">${t('mcx.midiOpenSeq')} ${LAUNCH_SVG}</button>
              <button type="button" class="abd-kit-btn mcx-midifx-action-btn" data-act="open-pads">${t('mcx.midiOpenPads')} ${LAUNCH_SVG}</button>
              <button type="button" class="abd-kit-btn mcx-midifx-action-btn" data-act="open-chords">${t('mcx.midiOpenChords')} ${LAUNCH_SVG}</button>
              <button type="button" class="abd-kit-btn mcx-midifx-action-btn" data-act="open-groove">${t('mcx.midiOpenGroove')} ${LAUNCH_SVG}</button>
            </div>
          </div>
          <p class="mcx-midifx-hint">${t('mcx.midiCard1Hint')}</p>
        </div>
      </section>

      <section class="mcx-module-card mcx-card-arp" title="${t('mcx.midiCard2Title')}">
        <div class="mcx-module-head">
          <span class="mcx-module-title">${t('mcx.midiCard2Head')}</span>
          <span class="mcx-module-badge is-fx">ARP FX</span>
        </div>
        <div class="mcx-module-body mcx-stack-col mcx-midifx-card-body">
          <div class="mcx-midifx-card-main">
            <div class="mcx-midifx-split-row">
              <button type="button" class="abd-kit-btn mcx-midifx-toggle-btn" id="mcx-drawer-arp-btn" data-act="drawer-arp">${t('mcx.midiArpOff')}</button>
              <button type="button" class="abd-kit-btn mcx-midifx-action-btn" data-act="open-arp">${t('mcx.midiConfigArp')} ${LAUNCH_SVG}</button>
            </div>
            <div class="mcx-midifx-footer-row"><button type="button" class="abd-kit-btn mcx-midifx-action-btn" id="mcx-btn-lock-part-perf" data-act="drawer-lock-perf" aria-pressed="false" title="${t('mcx.midiLockPerfTitle')}">${t('mcx.midiLockPerfBtn')}</button><button type="button" class="abd-kit-btn mcx-midifx-action-btn" data-act="open-midifx">Efectos MIDI ${LAUNCH_SVG}</button></div>
          </div>
          <p class="mcx-midifx-hint">${t('mcx.midiCard2Hint')}</p>
        </div>
      </section>

      <section class="mcx-module-card mcx-card-scale" title="${t('mcx.midiCard3Title')}">
        <div class="mcx-module-head">
          <span class="mcx-module-title">${t('mcx.midiCard3Head')}</span>
          <span class="mcx-module-badge">PITCH FX</span>
        </div>
        <div class="mcx-module-body mcx-stack-col mcx-midifx-card-body">
          <div class="mcx-midifx-card-main">
            <button type="button" class="abd-kit-btn mcx-midifx-toggle-btn is-active" id="mcx-midifx-tr-btn" data-act="drawer-tr">${t('mcx.midiTrOn')}</button>
            <div class="mcx-midifx-grid-2">
              <button type="button" class="abd-kit-btn mcx-midifx-action-btn" data-act="open-sysex">${t('mcx.midiOpenSysEx')} ${LAUNCH_SVG}</button>
              <button type="button" class="abd-kit-btn mcx-midifx-action-btn" data-act="open-midi-learn">${t('mcx.midiOpenLearn')} ${LAUNCH_SVG}</button>
            </div>
          </div>
          <p class="mcx-midifx-hint" id="mcx-midifx-tr-hint">${t('mcx.midiTrHint')}</p>
        </div>
      </section>

      <section class="mcx-module-card mcx-card-offsets" title="${t('mcx.midiCard4Title')}">
        <div class="mcx-module-head">
          <span class="mcx-module-title">${t('mcx.midiCard4Head')}</span>
          <span class="mcx-module-badge">PERF</span>
        </div>
        <div class="mcx-module-body mcx-stack-col mcx-midifx-card-body">
          <div class="mcx-midifx-card-main">
            <div class="mcx-midifx-perf-meta">
              <span class="mcx-midifx-summary" id="mcx-midifx-perf-summary">Structured Rompler · 10 macros + XY</span>
              <span class="mcx-midifx-offset-pill" id="mcx-midifx-offset-pill">${t('mcx.midiPerfOffsetsZero')}</span>
            </div>
            <div class="mcx-midifx-split-row">
              <button type="button" class="abd-kit-btn is-primary mcx-midifx-action-btn" data-act="open-performance">${t('mcx.midiOpenPerf')} ${LAUNCH_SVG}</button>
              <button type="button" class="abd-kit-btn mcx-midifx-action-btn" id="mcx-btn-reset-offsets" data-act="reset-offsets">${t('mcx.midiResetOffsets')}</button>
            </div>
          </div>
          <p class="mcx-midifx-hint">${t('mcx.midiCard4Hint')}</p>
        </div>
      </section>
    </div>
  `;
}
