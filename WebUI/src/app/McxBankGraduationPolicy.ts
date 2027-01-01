/**
 * ABDMCX0X -- McxBankGraduationPolicy.ts
 * Excluye del motor base `structured_rompler` cualquier banco graduado a su sinte dedicado o compatible.
 * Strictly < 120 lines.
 */

const GRADUATED_PATTERNS: ReadonlyArray<{ re: RegExp; engines: string[] }> = [
  { re: /(?:^|\/)emulator_i(?:\/|$)|(?:^|\/)e1[ab]?_/i, engines: ['emulator1_synth'] },
  { re: /^roland_d50(?:\.abdbank)?$/i, engines: ['la50_synth'] },
  { re: /^roland_d110(?:\.abdbank)?$/i, engines: ['d110_synth'] },
  { re: /^roland_(?:cm32|mt32)/i, engines: ['cm32_synth'] },
  { re: /^roland_d_?70(?:\b|_)/i, engines: ['d70_synth'] },
  { re: /^roland_(?:jv880|sr_jv80_)/i, engines: ['jv880_synth'] },
  { re: /^roland_(?:sn_)?u(?:110|220)/i, engines: ['u220_synth'] },
  { re: /^(?:roland_tr_drums|roland_mc303|mc303_)/i, engines: ['mc303_synth'] },
  { re: /^roland_tr808/i, engines: ['tr808_synth'] },
  { re: /^roland_tr909/i, engines: ['tr909_synth'] },
  { re: /^(?:roland_tr(?:505|626|707|727)|boss_dr_?(?:550|660)|casio_rz1|oberheim_d(?:mx|x)|emu_sp12(?:00)?)/i, engines: ['tr_digital_synth'] },
  { re: /^(?:roland_s(?:550|7\d\d)|bestservice_gigapack|northstar_drumscapes)/i, engines: ['roland_s7xx_synth'] },
  { re: /^emu_(?:proteus|hiphop|emax)/i, engines: ['emax_synth'] },
  { re: /^emu_eos/i, engines: ['eos_synth'] },
  { re: /^access_virus_/i, engines: ['mikrovius_synth'] },
  { re: /^akai_s9[05]0/i, engines: ['akai_s950_synth'] },
  { re: /^akai_s3(?:000|k)/i, engines: ['akai_s3k_synth'] },
  { re: /^akai_s[56]000/i, engines: ['akai_s56_synth'] },
  { re: /^akai_(?:z[48]|mpc4000)/i, engines: ['akai_z48_synth'] },
  { re: /^roland_system_?1m/i, engines: ['sys1m_synth'] },
  { re: /^oberheim_matrix_?(?:6|1000|6k|6000)/i, engines: ['matrix6k_synth'] },
];

export function stripBaseRomplerWhenGraduated(engines?: string[]): string[] {
  if (!Array.isArray(engines) || engines.length === 0) return [];
  const clean = Array.from(new Set(engines.map((e) => String(e || '').trim()).filter(Boolean)));
  const dedicated = clean.filter((e) => e !== 'structured_rompler');
  return dedicated.length > 0 ? dedicated : clean;
}

export function inferGraduatedEngines(idOrFilename?: string): string[] | null {
  const raw = String(idOrFilename || '').trim().replace(/\\/g, '/');
  if (!raw) return null;
  const base = raw.split('/').pop()?.replace(/\.abdbank$/i, '') || raw;
  for (const rule of GRADUATED_PATTERNS) {
    if (rule.re.test(raw) || rule.re.test(base)) return [...rule.engines];
  }
  return null;
}

export function resolveCanonicalBankEngines(opts: {
  id?: string;
  filename?: string;
  indexEngines?: string[];
  manifestEngines?: string[];
} = {}): string[] {
  const graduated = inferGraduatedEngines(opts.filename) || inferGraduatedEngines(opts.id);
  if (graduated) return graduated;
  const fromIdx = stripBaseRomplerWhenGraduated(opts.indexEngines);
  if (fromIdx.length > 0) return fromIdx;
  const fromMan = stripBaseRomplerWhenGraduated(opts.manifestEngines);
  if (fromMan.length > 0) return fromMan;
  return ['structured_rompler'];
}

export function isBankCompatibleWithEngine(
  bank: { id?: string; filename?: string; compatibleEngines?: string[] } | undefined | null,
  engineTypeId: string
): boolean {
  if (!bank || !engineTypeId) return false;
  const resolved = resolveCanonicalBankEngines({
    id: bank.id,
    filename: bank.filename,
    indexEngines: bank.compatibleEngines,
  });
  return resolved.includes(engineTypeId);
}
