/**
 * ABDMCX0X -- McxAppStateTypes.ts
 * UI component references interface for McxAppState.
 */

import type { McxTelemetry } from '../bridge/McxHostBridge';
import type { MultiBusFxRackModal, GlobalLfoModal, PianoRollModal, GrooveShuffleModal, MpcPadModal, GrooveArpeggiatorModal } from '@abdsynths/shared/components';
import type { McxBankRail } from '../ui/McxBankRail';
import type { McxStepStrip } from '../ui/McxStepStrip';
import type { McxToneDrawer } from '../ui/McxToneDrawer';
import type { McxSongDrawer } from '../ui/McxSongDrawer';
import type { McxSceneBar } from '../ui/McxSceneBar';
import type { McxMasterPanel } from '../ui/McxMasterPanel';
import type { McxInstrumentRouteModal } from '../ui/McxInstrumentRouteModal';
import type { McxSynthModal } from '../ui/McxSynthModal';
import type { McxRackColumn } from '../ui/McxRackColumn';
import type { McxGlobalDrawer } from '../ui/McxGlobalDrawer';
import type { McxSettingsModal } from '../ui/McxSettingsModal';
import type { McxPerformanceModal } from '../ui/McxPerformanceModal';
import type { McxSysExInspectorModal } from '../ui/McxSysExInspectorModal';
import type { McxChordModal } from '../ui/McxChordModal';
import type { McxQLinksBar } from '../ui/McxQLinksBar';
import type { McxMegamixModal } from '../ui/McxMegamixModal';
import type { McxNavbar } from '../ui/McxNavbar';
import type { McxLiveTransposeHandle } from './McxLiveTranspose';

export interface McxUiRefs {
  navbar?: McxNavbar | null;
  stepStrip?: McxStepStrip | null; bankRail?: McxBankRail | null; toneDrawer?: McxToneDrawer | null;
  songDrawer?: McxSongDrawer | null; sceneBar?: McxSceneBar | null;
  masterPanel?: McxMasterPanel | null; routeModal?: McxInstrumentRouteModal | null;
  synthModal?: McxSynthModal | null; rackColumn?: McxRackColumn | null;
  globalDrawer?: McxGlobalDrawer | null; settingsModal?: McxSettingsModal | null;
  fxRackModal?: MultiBusFxRackModal | null; globalLfoModal?: GlobalLfoModal | null;
  pianoRollModal?: PianoRollModal | null; grooveModal?: GrooveShuffleModal | null;
  padModal?: MpcPadModal | null; arpModal?: GrooveArpeggiatorModal | null; chordModal?: McxChordModal | null;
  midiFx?: ReturnType<typeof import('./McxMidiFxWiring').mountMidiFxWiring> | null;
  performanceModal?: McxPerformanceModal | null; sysexInspector?: McxSysExInspectorModal | null;
  qlinksBar?: McxQLinksBar | null; megamixModal?: McxMegamixModal | null;
  keyboard?: {
    setPlayableNotes(notes: number[] | null): void; setScaleFilter?(type: string | null, root?: number): void;
    disableScaleFilter?(): void; setScaleSnapMode?(mode: 'block' | 'snap' | 'highlight'): void;
    setTranspose?(semitones: number, emit?: boolean): void; toggleTransposeArm?(): void;
    isTransposeArmed?(): boolean; interceptTransposeNoteOn?(midiNote: number): boolean;
  } | null;
  liveTranspose?: McxLiveTransposeHandle | null;
  onUndo?: () => void; onRedo?: () => void; onToggleCompare?: () => void; onCaptureCompare?: () => void;
  onSongTelemetry?: (tel: McxTelemetry) => void;
  queuePartMute?: (partIdx: number) => boolean;
  queueBankMute?: (bankIdx: number) => boolean;
  onToggleMuteQuantized?: () => void;
  isMuteQuantized?: () => boolean;
  getQueuedPartMutes?: () => ReadonlySet<number>;
  getQueuedBankMutes?: () => ReadonlySet<number>;
  triggerLiveScene?: (idx: number, immediate?: boolean) => void;
  toggleSongDrawer?: () => void; refreshSongLocale?: () => void;
  onSavePreset?: (isMulti: boolean) => void; onOpenBankFile?: () => void; onPanic?: () => void;
  onToggleProbe?: () => void; onOpenExport?: () => void; onOpenMidiLearn?: () => void; getSongState?: () => any;
  onNewProject?: () => void; onSaveProject?: () => void; onOpenProject?: () => void;
}
