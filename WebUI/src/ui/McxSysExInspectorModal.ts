/**
 * ABDMCX0X -- McxSysExInspectorModal.ts
 * Modeless SysEx workbench wrapping the ABDShared LiveSysExInspector component.
 * Canonical WebFrame createModalDialog implementation (< 150 lines).
 */
import '@abdsynths/shared/components/live-sysex-inspector/LiveSysExInspector.css';
import '../styles/mcx-sysex-inspector.css';
import { createLiveSysExInspector, type LiveSysExInspector } from '@abdsynths/shared/components/live-sysex-inspector';
import { createModalDialog, type ModalDialogInstance } from '@abdsynths/shared/components';
import type { McxHostBridge } from '../bridge/McxHostBridge';
import { decodeHex, formatHex, validateSysExFrame } from '../midi/McxHardwareMidiOutput';
import { nativeHardwareEvents } from '../midi/McxHardwareNativeBus';

const IDENTITY_REQUEST = [0xf0, 0x7e, 0x7f, 0x06, 0x01, 0xf7];

export interface McxSysExInspectorOptions {
  bridge: McxHostBridge;
  getPartState: (idx: number) => { midiPortIndex?: number };
  setLcdLine2?: (text: string) => void;
}

export class McxSysExInspectorModal {
  private readonly shell: ModalDialogInstance;
  private readonly inspector: LiveSysExInspector;
  private readonly opts: McxSysExInspectorOptions;
  private readonly offTrace: () => void;
  private readonly bindings: Array<[any, (ev: any) => void]> = [];
  private access: any = null;
  private outputs: any[] = [];
  private currentPart = 0;
  private lastKey = '';
  private lastAt = 0;

  constructor(opts: McxSysExInspectorOptions) {
    this.opts = opts;
    this.shell = createModalDialog({
      id: 'mcx-sysex-inspector-dialog',
      badge: 'SYSEX',
      title: 'INSPECTOR & EDITOR SYSEX',
      subtitle: 'Live Hex Workbench',
      className: 'mcx-sysex-inspector-dialog',
      closeLabel: 'Cerrar (Esc)',
    });

    this.shell.actionsWrap.innerHTML = `
      <button type="button" class="btn btn-xs btn-outline" data-act="identity">Identity Req</button>
      <button type="button" class="btn btn-xs btn-primary" data-act="send">Send Edited</button>
    `;
    this.shell.actionsWrap.appendChild(this.shell.closeBtn);

    const mount = document.createElement('div');
    mount.className = 'mcx-sysex-mount';
    this.shell.body.appendChild(mount);

    this.inspector = createLiveSysExInspector({
      container: mount, title: 'SysEx Inspector', bytesPerRow: 16,
      onByteEdited: () => this.opts.setLcdLine2?.('SYSEX EDIT READY'),
    });

    this.shell.dialog.addEventListener('click', (ev) => {
      const act = (ev.target as HTMLElement | null)?.closest<HTMLElement>('[data-act]')?.dataset.act;
      if (act === 'identity') this.sendIdentity();
      else if (act === 'send') this.sendEdited();
    });

    this.offTrace = nativeHardwareEvents.on((ev) => {
      if (ev.type === 'midiSysExTrace') this.applyTrace(ev.direction, ev.portIndex, ev.bytesHex);
    });
  }

  public isOpen(): boolean { return this.shell.isOpen(); }

  public open(partIdx: number): void {
    this.currentPart = partIdx;
    if (this.opts.bridge.isNative) {
      this.opts.bridge.sendCommand?.({ type: 'openSysExMonitor' }, { type: 'NOOP' });
    } else void this.ensureWebMidi();
    this.shell.open();
    this.inspector.show();
  }

  public close(): void {
    if (this.opts.bridge.isNative) this.opts.bridge.sendCommand?.({ type: 'closeSysExMonitor' }, { type: 'NOOP' });
    this.inspector.hide();
    this.shell.close();
  }

  public destroy(): void {
    if (this.opts.bridge.isNative) this.opts.bridge.sendCommand?.({ type: 'closeSysExMonitor' }, { type: 'NOOP' });
    this.offTrace();
    this.bindings.forEach(([input, cb]) => input.removeEventListener?.('midimessage', cb));
    this.bindings.length = 0;
    this.inspector.destroy();
    this.shell.destroy();
  }

  private async ensureWebMidi(): Promise<boolean> {
    if (this.access || typeof navigator === 'undefined' || !('requestMIDIAccess' in navigator)) return this.access !== null;
    try {
      this.access = await (navigator as any).requestMIDIAccess({ sysex: true });
      this.outputs = Array.from(this.access.outputs?.values?.() ?? []);
      let port = 1;
      for (const input of Array.from(this.access.inputs?.values?.() ?? []) as any[]) {
        const cb = (ev: any): void => this.inputMessage(port, ev?.data);
        input.addEventListener?.('midimessage', cb);
        this.bindings.push([input, cb]);
        ++port;
      }
      return true;
    } catch { return false; }
  }

  private inputMessage(portIndex: number, data: Uint8Array | undefined): void {
    if (!data || data[0] !== 0xf0) return;
    const bytes = Array.from(data, Number);
    this.inspector.setBuffer(bytes);
    this.emitTrace('in', portIndex, bytes);
  }

  private emitTrace(direction: 'in' | 'out', portIndex: number, bytes: number[]): void {
    nativeHardwareEvents.emit({ type: 'midiSysExTrace', direction, portIndex, bytesHex: formatHex(bytes) });
  }

  private applyTrace(direction: 'in' | 'out', portIndex: number, bytesHex: string): void {
    const key = `${direction}:${portIndex}:${bytesHex}`;
    const now = Date.now();
    if (key === this.lastKey && now - this.lastAt < 120) return;
    this.lastKey = key; this.lastAt = now;
    this.inspector.setBuffer(decodeHex(bytesHex));
  }

  private getPort(): number {
    return Math.max(0, Math.round(this.opts.getPartState(this.currentPart)?.midiPortIndex ?? 0));
  }

  private transmit(bytes: number[]): void {
    if (!validateSysExFrame(bytes)) { this.opts.setLcdLine2?.('SYSEX INVALID FRAME'); return; }
    const port = this.getPort();
    if (this.opts.bridge.isNative) {
      this.opts.bridge.sendCommand?.({ type: 'sendHardwareMidiFrame', portIndex: port, bytesHex: formatHex(bytes) }, { type: 'NOOP' });
    } else {
      void this.ensureWebMidi().then(() => {
        try { this.outputs[Math.max(0, port - 1)]?.send(new Uint8Array(bytes)); } catch { /* dropped frame */ }
      });
    }
    this.emitTrace('out', port, bytes);
    this.opts.setLcdLine2?.(`SYSEX SENT: ${bytes.length} B`);
  }

  private sendEdited(): void { this.transmit(Array.from(this.inspector.getBuffer(), Number)); }
  private sendIdentity(): void { this.transmit([...IDENTITY_REQUEST]); }
}
