/**
 * ABDMCX0X -- McxHardwareRouteBinding.ts
 * Per-part hardware selector and identity discovery for External MIDI / A+B LAYER routes.
 * Strict limit: < 180 lines. 0 #hex colors.
 */
import { getHardwareIdentity } from '@abdsynths/shared/contracts/hardware-identity-catalog';
import type { McxHostBridge } from '../bridge/McxHostBridge';
import type { McxPartUiState } from '../ui/McxPartState';
import { getKnownHardwareContracts, nativeHardwareEvents } from './McxHardwareNativeBus';
import { createWebMidiDiscovery } from './McxWebMidiDiscovery';

export interface McxHardwareRouteHost {
  bridge: McxHostBridge;
  part: number;
  root: HTMLElement;
  getPartState: (idx: number) => McxPartUiState;
  onPartUpdated: (idx: number) => void;
  setLcdLine2: (text: string) => void;
  render: () => void;
}

let activeHost: McxHardwareRouteHost | null = null;
let subscribed = false;

function ensureSubscription(): void {
  if (subscribed) return;
  subscribed = true;
  nativeHardwareEvents.on((ev) => {
    const host = activeHost;
    if (!host || ev.type !== 'hardwareProfileChanged' || ev.part !== host.part) return;
    const ps = host.getPartState(host.part);
    ps.hardwareVerified = Boolean(ev.assigned) && ps.hardwareProfileId === ev.hardwareProfileId;
    host.setLcdLine2(ps.hardwareVerified ? 'HARDWARE VERIFIED' : 'HARDWARE UNVERIFIED');
    host.onPartUpdated(host.part);
    host.render();
  });
}

export function bindHardwareRouteControls(host: McxHardwareRouteHost): void {
  activeHost = host;
  ensureSubscription();
  const ps = host.getPartState(host.part);
  const select = host.root.querySelector<HTMLSelectElement>('#mcx-route-hardware');
  const detect = host.root.querySelector<HTMLElement>('[data-act="detect-hardware"]');
  if (select) {
    select.addEventListener('change', () => {
      const id = select.value;
      const contract = getKnownHardwareContracts().find((c) => c.hardwareId === id);
      ps.hardwareProfileId = id;
      ps.hardwareDeviceName = contract?.displayName ?? '';
      ps.hardwareVerified = false;
      host.bridge.sendCommand?.({ type: 'setPartHardwareProfile', part: host.part, hardwareProfileId: id }, { type: 'NOOP' });
      host.setLcdLine2(id ? `HW: ${contract?.displayName ?? id}` : 'HW: NONE');
      host.onPartUpdated(host.part);
      host.render();
    });
  }
  if (detect) detect.addEventListener('click', () => void runDetection(host));
}

interface DetectedHardware {
  id: string; name: string; inPort: number; outPort: number; midiChannel: number; verified: boolean;
}

async function runDetection(host: McxHardwareRouteHost): Promise<void> {
  const ps = host.getPartState(host.part);
  const preferred = getKnownHardwareContracts().map((c) => c.hardwareId);
  host.setLcdLine2('DETECTANDO HARDWARE...');
  if (host.bridge.isNative) {
    let done = false;
    let off: () => void = () => {};
    off = nativeHardwareEvents.on((ev) => {
      if (done || ev.type !== 'hardwareScanResult') return;
      done = true; off();
      const device = ev.devices.find((d) => d.isSysExVerified)
        ?? ev.devices.find((d) => d.hardwareId === ps.hardwareProfileId)
        ?? ev.devices[0];
      if (!device) { host.setLcdLine2('HW NO DETECTADO'); host.render(); return; }
      applyDetected(host, {
        id: device.hardwareId, name: device.displayName, inPort: device.inPortIndex,
        outPort: device.portIndex, midiChannel: device.midiChannel, verified: device.isSysExVerified,
      });
    });
    host.bridge.sendCommand?.({ type: 'scanHardwareMidi', timeoutMs: 250 }, { type: 'NOOP' });
    return;
  }
  const discovery = createWebMidiDiscovery({ preferredIds: preferred });
  const results = await discovery.scan();
  const found = results.find((r) => r.isSysExVerified) ?? results[0];
  discovery.destroy();
  if (!found) { host.setLcdLine2('HW NO DETECTADO'); host.render(); return; }
  applyDetected(host, {
    id: found.hardwareId, name: found.displayName, inPort: found.inPortIndex,
    outPort: found.outPortIndex, midiChannel: found.midiChannel, verified: found.isSysExVerified,
  });
}

function applyDetected(host: McxHardwareRouteHost, found: DetectedHardware): void {
  const ps = host.getPartState(host.part);
  const channel = Math.max(1, Math.min(16, found.midiChannel || getHardwareIdentity(found.id)?.midiDefaultChannel || ps.midiChannel || 1));
  ps.hardwareProfileId = found.id;
  ps.hardwareDeviceName = found.name;
  ps.hardwareVerified = found.verified;
  ps.midiChannel = channel;
  host.bridge.setParam(host.part, 'partMidiChannel', channel);
  if (found.inPort > 0) {
    ps.midiInPortIndex = found.inPort;
    ps.midiInDeviceName = found.name;
    host.bridge.setPartMidiDevice(host.part, 'input', found.inPort, found.name);
  }
  if (found.outPort > 0) {
    ps.midiPortIndex = found.outPort;
    ps.midiOutDeviceName = found.name;
    host.bridge.setPartMidiDevice(host.part, 'output', found.outPort, found.name);
  }
  const probePort = found.outPort > 0 ? found.outPort : found.inPort;
  if (probePort > 0) {
    host.bridge.sendCommand?.({
      type: 'probeHardwareMidiPort', part: host.part, portIndex: probePort,
      direction: found.outPort > 0 ? 'output' : 'input',
      deviceName: found.name, hardwareProfileId: found.id,
    }, { type: 'NOOP' });
  } else {
    host.bridge.sendCommand?.({ type: 'setPartHardwareProfile', part: host.part, hardwareProfileId: found.id }, { type: 'NOOP' });
  }
  host.setLcdLine2(`${found.verified ? 'VERIFIED' : 'HW'}: ${found.name || found.id}`);
  host.onPartUpdated(host.part);
  host.render();
}
