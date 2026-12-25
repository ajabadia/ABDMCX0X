/**
 * ABDMCX0X -- McxFxRackBridge.ts
 * Multi-Bus FX Rack bridge adapter connecting shared UI modal to McxHostBridge.
 */

import type { FxRackBridgeAdapter } from '@abdsynths/shared/components';
import type { McxHostBridge } from '../bridge/McxHostBridge';
import type { McxAppState } from './McxAppState';

export function createFxRackBridge(bridge: McxHostBridge, state: McxAppState): FxRackBridgeAdapter {
  const busLbl = ['REV (A)', 'CHO (B)', 'DEL (C)', 'AUX (D)'], gateLbl = ['DUCK', 'GATE REV', 'FREEZE', 'KILL'];
  return {
    setTopology: (topo) => { bridge.setFxTopology(topo); state.setLcdLine2(`FX RACK TOPOLOGY: ${topo}`); },
    setMacro: (slot, m) => bridge.setParam(state.focusedPart, slot === 0 ? 'reverbMacro' : 'chorusMacro', m),
    setCascadeInjections: (cho, del) => { bridge.setFxCascade(cho, del); state.setLcdLine2(`CASCADE: CHO ${Math.round(cho * 100)}% | DEL ${Math.round(del * 100)}%`); },
    muteSendBus: (b, m) => { bridge.setSendBusMute(b, m); state.setLcdLine2(`BUS ${busLbl[b] ?? b} ${m ? 'MUTED' : 'ACTIVE'}`); },
    setMute: (b, m) => { bridge.setSendBusMute(b, m); state.setLcdLine2(`BUS ${busLbl[b] ?? b} ${m ? 'MUTED' : 'ACTIVE'}`); },
    setGate: (g, v) => { bridge.setFxGate(g, v); state.setLcdLine2(`FX GATE [${gateLbl[g] ?? g}]: ${v >= 0.5 ? 'ON' : 'OFF'}`); },
    setTempoSync: (en) => { bridge.setFxTempoSync(en); state.setLcdLine2(`FX TEMPO SYNC: ${en ? 'ON' : 'FREE'}`); },
    setLimiterEnabled: (en) => { bridge.setLimiterEnabled(en); state.refs.masterPanel?.setLimiterEnabled(en); state.setLcdLine2(`LIMITER: ${en ? 'ON' : 'BYPASS'}`); },
    setLimiterCeilingDb: (db) => { bridge.setLimiterCeilingDb(db); state.setLcdLine2(`LIMITER CEILING: ${db.toFixed(1)} dB`); },
    setParam: (p, v) => {
      if (p === 'masterTempoBpm') {
        state.globalSettings.standaloneBpm = v; bridge.setTempo(v);
        state.refs.masterPanel?.setBpm(v); state.refs.stepStrip?.setBpm(v); state.refs.globalLfoModal?.setBpm(v);
      } else if (p === 'limCeiling') bridge.setLimiterCeilingDb(v);
      else if (p === 'limEnabled') { bridge.setLimiterEnabled(v >= 0.5); state.refs.masterPanel?.setLimiterEnabled(v >= 0.5); }
      else if (p === 'tempoSync') bridge.setFxTempoSync(v >= 0.5);
      else if (p === 'duckManual') bridge.setDuckMode(0, v >= 0.5);
      else if (p === 'duckAudio') bridge.setDuckMode(1, v >= 0.5);
      else if (p === 'duckMidi') bridge.setDuckMode(2, v >= 0.5);
      state.setLcdLine2(`FX ${p}: ${Number(v).toFixed(2).replace(/\.00$/, '')}`);
    },
    setSidechainConfig: (cfg: any) => {
      bridge.setSidechainConfig(cfg);
      state.setLcdLine2(`SIDECHAIN: DEPTH ${Math.round(cfg.depthDb)}dB · REL ${cfg.releaseSyncDiv > 0 ? 'SYNC' : `${Math.round(cfg.releaseMs)}ms`}`);
    },
    setDuckMode: (kind: 0 | 1 | 2, enabled: boolean) => { bridge.setDuckMode(kind, enabled); },
  };
}
