/**
 * ABDMCX0X -- McxNavbarMenus.ts
 * Desktop menu bar definition for McxNavbar (File / Edit / Tools / Help + MPC Compact Menu).
 * Strict line limit: < 120 lines.
 */

import { THEME_FAMILIES } from './ThemeManager';

export function buildMcxNavbarMenus() {
  const fileItems = [
    { id: 90, label: 'New Project', labelEs: 'Nuevo Proyecto', action: 'newProject', shortcut: 'Ctrl+N' },
    {
      id: 91, label: 'New From Template...', labelEs: 'Nuevo desde Plantilla...', submenu: [
        { id: 910, label: 'Empty (Clean Slate)', labelEs: 'Vacío (Desde Cero)', action: 'template', value: 'empty' },
        { id: 911, label: 'Factory Demo (MC-303)', labelEs: 'Demo de Fábrica (MC-303)', action: 'template', value: 'factory' },
        { id: 912, label: 'Basic 8-Track Starter', labelEs: 'Iniciador 8 Pistas Básico', action: 'template', value: 'starter8' },
        { id: 913, label: 'Electronic / Synthwave', labelEs: 'Electrónica / Synthwave', action: 'template', value: 'electronic' },
        { id: 914, label: 'Live Performance 64P', labelEs: 'Directo 64P (MIDI Externo)', action: 'template', value: 'live64' },
      ],
    },
    { separator: true },
    { id: 92, label: 'Open Project (.mcxprj)...', labelEs: 'Abrir Proyecto (.mcxprj)...', action: 'openProject', shortcut: 'Ctrl+O' },
    { id: 93, label: 'Save Project (.mcxprj)', labelEs: 'Guardar Proyecto (.mcxprj)', action: 'saveProject', shortcut: 'Ctrl+S' },
    { id: 94, label: 'Save Project As...', labelEs: 'Guardar Proyecto Como...', action: 'saveProjectAs', shortcut: 'Ctrl+Shift+S' },
    {
      id: 950, label: 'Save Preset...', labelEs: 'Guardar Preset...', submenu: [
        { id: 95, label: 'Save Part Preset...', labelEs: 'Guardar Preset de Parte...', action: 'savePartPreset' },
        { id: 96, label: 'Save Multi Preset...', labelEs: 'Guardar Preset Multi...', action: 'saveMultiPreset' },
      ],
    },
    { separator: true },
    { id: 106, label: 'Export MIDI / WAV Audio...', labelEs: 'Exportar MIDI / Audio WAV...', action: 'openExport', shortcut: 'Ctrl+E' },
    { id: 100, label: 'Configure Working Folder...', labelEs: 'Configurar Directorio de Trabajo...', action: 'configureFolder' },
    { id: 101, label: 'Unified Bank Manager...', labelEs: 'Gestor de Bancos (Workspace)...', action: 'openBankManager' },
    { separator: true },
    { id: 102, label: 'Factory Preset Reset', labelEs: 'Restablecer Fábrica', action: 'factoryReset' },
  ];

  const editItems = [
    { id: 210, label: 'Undo', labelEs: 'Deshacer', action: 'undo', shortcut: 'Ctrl+Z' },
    { id: 211, label: 'Redo', labelEs: 'Rehacer', action: 'redo', shortcut: 'Ctrl+Y' },
    { id: 212, label: 'Compare A/B', labelEs: 'Comparar A/B', action: 'toggleCompare', shortcut: 'Ctrl+Shift+B' },
    { id: 213, label: 'Capture Compare Baseline (A)', labelEs: 'Fijar Referencia Compare (A)', action: 'captureCompare' },
    { separator: true },
    { id: 200, label: 'Global Settings...', labelEs: 'Ajustes Globales...', action: 'openSettings', shortcut: 'Ctrl+,' },
    { id: 201, label: 'All Notes Off (Panic)', labelEs: 'Silenciar Todo (Pánico)', action: 'panic', shortcut: 'Esc' },
    { separator: true },
    {
      id: 203, label: 'Visual Theme', labelEs: 'Tema Visual',
      submenu: [
        { id: 220, label: 'Toggle Light / Dark', labelEs: 'Cambiar Claro / Oscuro', action: 'toggleScheme' },
        { separator: true },
        ...THEME_FAMILIES.map((f, idx) => ({ id: 221 + idx, label: f.label, labelEs: f.label, action: 'themeFamily', value: f.key })),
      ],
    },
    {
      id: 204, label: 'Language', labelEs: 'Idioma',
      submenu: [
        { id: 241, label: 'Español (ES)', labelEs: 'Español (ES)', action: 'locale', value: 'es' },
        { id: 242, label: 'English (EN)', labelEs: 'English (EN)', action: 'locale', value: 'en' },
      ],
    },
  ];

  const toolsItems = [
    { id: 300, label: 'Master Multi-Bus FX Rack...', labelEs: 'Rack Multibus de Efectos...', action: 'openFxRack', shortcut: 'Ctrl+F' },
    { id: 302, label: 'Master Global LFOs...', labelEs: 'LFOs Globales (Master)...', action: 'openGlobalLfo', shortcut: 'Ctrl+L' },
    { id: 303, label: 'Piano Roll Sequencer...', labelEs: 'Secuenciador Rollo Pianola...', action: 'openPianoRoll', shortcut: 'Ctrl+P' },
    { id: 304, label: 'Master Groove & Shuffle...', labelEs: 'Groove y Shuffle Maestro...', action: 'openGroove', shortcut: 'Ctrl+G' },
    { id: 305, label: 'Song Mode & Live Scenes...', labelEs: 'Modo Canción y Escenas...', action: 'openSong', shortcut: 'Ctrl+M' },
    { id: 308, label: 'Bar-Quantized Megamix...', labelEs: 'Lanzador Megamix (Compás)...', action: 'openMegamix', shortcut: 'Ctrl+J' },
    { id: 306, label: 'MIDI Learn Matrix...', labelEs: 'Matriz MIDI Learn...', action: 'openMidiLearn', shortcut: 'Alt+L' },
    { id: 307, label: 'Performance Deck...', labelEs: 'Superficie Performance...', action: 'openPerformance', shortcut: 'Ctrl+K' },
    { id: 313, label: 'Part Routing & Destination...', labelEs: 'Asignación de Pista (Ruteo)...', action: 'openRoute', shortcut: 'Ctrl+I' },
    { id: 314, label: 'Synth Engine Editor (DSP)...', labelEs: 'Editor de Sintetizador (DSP)...', action: 'openSynth', shortcut: 'Alt+S' },
    { id: 309, label: 'Groove Arpeggiator (Part)...', labelEs: 'Arpegiador Groove (Pista)...', action: 'openArp', shortcut: 'Ctrl+Shift+A' },
    { id: 310, label: 'MPC Pads Matrix (4x4)...', labelEs: 'Matriz de Pads MPC (4x4)...', action: 'openPads', shortcut: 'Ctrl+Shift+D' },
    { id: 311, label: 'Chord Voicing & Strum...', labelEs: 'Teclado & Acordes (Pista)...', action: 'openChords', shortcut: 'Ctrl+Shift+C' },
    { id: 319, label: 'MIDI Effects Rack (Part)...', labelEs: 'Efectos MIDI en Cadena (Pista)...', action: 'openMidiFx', shortcut: 'Ctrl+Shift+M' },
    { id: 312, label: 'Global Session Drawer...', labelEs: 'Parámetros Globales (Sesión)...', action: 'openGlobalSession', shortcut: 'Alt+G' },
    { id: 316, label: 'Live SysEx Inspector...', labelEs: 'Visor SysEx en Vivo (Inspector)...', action: 'openSysExInspector', shortcut: 'Alt+X' },
    { id: 320, label: 'MIDI Monitor...', labelEs: 'Monitor MIDI...', action: 'openMidiMonitor', shortcut: 'Ctrl+Shift+L' },
    { id: 318, label: 'Part Settings (Tone & Synthesis)...', labelEs: 'Ajustes de Parte (Tono y Síntesis)...', action: 'openToneDrawer', shortcut: 'Ctrl+T' },
    { id: 301, label: '440 Hz Signal Probe...', labelEs: 'Sonda de Señal 440 Hz...', action: 'toggleProbe', shortcut: 'Ctrl+4' },
    { separator: true },
    { id: 317, label: 'Export MIDI / Audio WAV...', labelEs: 'Exportar MIDI / Audio WAV...', action: 'openExport', shortcut: 'Ctrl+E' },
  ];

  const helpItems = [
    { id: 901, label: 'Check for Updates...', labelEs: 'Buscar Actualizaciones...', action: 'checkForUpdates' },
    { separator: true },
    { id: 902, label: 'About ABDMCX0X...', labelEs: 'Acerca de ABDMCX0X...', action: 'about', shortcut: 'F1' },
  ];

  return [
    { name: 'File', nameEs: 'Archivo', items: fileItems },
    { name: 'Edit', nameEs: 'Edición', items: editItems },
    { name: 'Tools', nameEs: 'Herramientas', items: toolsItems },
    { name: 'Help', nameEs: 'Ayuda', items: helpItems },
  ];
}
