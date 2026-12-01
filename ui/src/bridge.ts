import * as Juce from '@juce-framework/webview';
import type { PadPatch, Candidate, ExportResult, Meters, SeqState, SoratoState } from './types';
import { PREVIEW_BIT, emptyState } from './types';

/** Everything the UI can ask the plugin to do. In a plain browser (npm run dev) a small fake backend answers instead. */

// Importing the JUCE package creates an empty placeholder `window.__JUCE__` in a normal browser,
// so "am I inside the plugin?" means "did the plugin register its native functions?".
export const insideJuce =
  typeof window !== 'undefined' && window.__JUCE__?.initialisationData?.__juce__functions?.includes('getState') === true;

export interface Backend {
  getState(): Promise<SoratoState>;
  browse(): Promise<void>;
  loadDemo(): Promise<void>;
  loadDemoSong(): Promise<void>;
  /** Loops a part of the open song so it can be heard before choosing. */
  preview(start: number, end: number): void;
  stopPreview(): void;
  /** Turns a part of the open song into chops on the pads. */
  pickRegion(start: number, end: number): void;
  backToSong(): void;
  triggerPad(index: number, down: boolean, velocity?: number): void;
  setPad(index: number, settings: PadPatch): void;
  rechop(maxChops: number, sensitivity: number): void;
  setChops(starts: number[]): void;
  /** Replaces the loop pattern (steps, swing and the 0/1 rows). */
  setSequence(seq: Pick<SeqState, 'steps' | 'swing' | 'pattern'>): void;
  /** Plays the loop on Sorato's own clock. The host's play button drives it too. */
  setSeqPlaying(playing: boolean): void;
  /** Tempo sync with the project: 0 off, 1 Speed, 2 Keep pitch. */
  setSyncMode(mode: 0 | 1 | 2): void;
  /** Mono: a new pad cuts the others. Poly: pads play together. */
  setMono(mono: boolean): void;
  /** Shifts the key of the whole sample, in semitones (-12..12). */
  setKeyShift(semitones: number): void;
  /** Corrects the sample's tempo (half or double time). 0 = back to the detected tempo. */
  setSampleBpm(bpm: number): void;
  exportNow(options: { chops: boolean; loopMidi: boolean; loopAudio: boolean }): Promise<ExportResult>;
  revealFolder(path: string): void;
  undo(): void;
  redo(): void;
  /** A file dropped on the window: sent to the plugin in chunks (the web view gives no file path). */
  uploadFile(file: File, onProgress?: (fraction: number) => void): Promise<void>;
}

type Listener = (payload: unknown) => void;

/** Subscribes to an event sent by the plugin ("state", "meters"). Returns an unsubscribe function. */
export function onEvent(name: 'state' | 'meters', fn: Listener): () => void {
  if (insideJuce) {
    const token = window.__JUCE__.backend.addEventListener(name, fn);
    return () => window.__JUCE__.backend.removeEventListener(token);
  }
  let set = mockListeners.get(name);
  if (!set) {
    set = new Set();
    mockListeners.set(name, set);
  }
  set.add(fn);
  return () => void set.delete(fn);
}

function juceBackend(): Backend {
  const fn = (name: string) => Juce.getNativeFunction(name);
  const getState = fn('getState');
  const browse = fn('browse');
  const loadDemo = fn('loadDemo');
  const loadDemoSong = fn('loadDemoSong');
  const preview = fn('preview');
  const stopPreview = fn('stopPreview');
  const pickRegion = fn('pickRegion');
  const backToSong = fn('backToSong');
  const triggerPad = fn('triggerPad');
  const setPad = fn('setPad');
  const rechop = fn('rechop');
  const setChops = fn('setChops');
  const uploadChunk = fn('uploadChunk');
  const setSequence = fn('setSequence');
  const setSeqPlaying = fn('setSeqPlaying');
  const setSyncMode = fn('setSyncMode');
  const setMono = fn('setMono');
  const setKeyShift = fn('setKeyShift');
  const setSampleBpm = fn('setSampleBpm');
  const exportNow = fn('exportNow');
  const revealFolder = fn('revealFolder');
  const undo = fn('undo');
  const redo = fn('redo');

  return {
    getState: async () => (await getState()) as SoratoState,
    browse: async () => void (await browse()),
    loadDemo: async () => void (await loadDemo()),
    loadDemoSong: async () => void (await loadDemoSong()),
    preview: (a, b) => void preview(a, b),
    stopPreview: () => void stopPreview(),
    pickRegion: (a, b) => void pickRegion(a, b),
    backToSong: () => void backToSong(),
    triggerPad: (i, down, v = 1) => void triggerPad(i, down, v),
    setPad: (i, s) => void setPad(i, s),
    rechop: (n, s) => void rechop(n, s),
    setChops: (c) => void setChops(c),
    setSequence: (s) => void setSequence(s),
    setSeqPlaying: (p) => void setSeqPlaying(p),
    setSyncMode: (m) => void setSyncMode(m),
    setMono: (m) => void setMono(m),
    setKeyShift: (s) => void setKeyShift(s),
    setSampleBpm: (b) => void setSampleBpm(b),
    exportNow: async (o) => (await exportNow(o)) as ExportResult,
    revealFolder: (p) => void revealFolder(p),
    undo: () => void undo(),
    redo: () => void redo(),
    uploadFile: async (file, onProgress) => {
      const CHUNK = 512 * 1024;
      const total = Math.max(1, Math.ceil(file.size / CHUNK));
      for (let i = 0; i < total; i++) {
        const bytes = new Uint8Array(await file.slice(i * CHUNK, (i + 1) * CHUNK).arrayBuffer());
        let bin = '';
        for (let j = 0; j < bytes.length; j += 0x8000) bin += String.fromCharCode(...bytes.subarray(j, j + 0x8000));
        await uploadChunk(file.name, i, total, btoa(bin));
        onProgress?.((i + 1) / total);
      }
    },
  };
}

// ---------------------------------------------------------------------------------------------
// Fake backend for working on the UI in a normal browser.
// ---------------------------------------------------------------------------------------------

const mockListeners = new Map<string, Set<Listener>>();
const emit = (name: string, payload: unknown) => mockListeners.get(name)?.forEach((l) => l(payload));

function mockBackend(): Backend {
  let state: SoratoState = structuredClone(emptyState);
  const LOOP = 5.217;
  const SONG = 73;
  const loopChops = [0, 0.57, 1.04, 1.74, 2.45, 3.13, 3.76, 4.49];
  let mask = 0;
  let source: { duration: number; peaks: number[]; candidates: Candidate[] } | null = null;

  const loopPeaks = () => {
    const out: number[] = [];
    for (let i = 0; i < 1600; i++) {
      const beat = (i / 1600 * 8) % 1;
      const env = Math.exp(-beat * 4) * (0.5 + 0.5 * Math.abs(Math.sin(i * 0.37)));
      out.push(-Math.min(1, env), Math.min(1, env));
    }
    return out;
  };

  const songPeaks = () => {
    const out: number[] = [];
    for (let i = 0; i < 1600; i++) {
      const t = (i / 1600) * SONG;
      const bar = 10.43;
      const loud = (t > bar && t < 3 * bar) || (t > 4 * bar && t < 6.4 * bar) ? 0.8 : t > 3 * bar && t < 4 * bar ? 0.4 : 0.2;
      const env = loud * (0.6 + 0.4 * Math.abs(Math.sin(i * 0.9)));
      out.push(-env, env);
    }
    return out;
  };

  const assign = () => {
    state.pads = state.pads.map((p, i) => {
      const has = i < state.chops.length;
      const dur = state.duration ?? LOOP;
      return { ...p, assigned: has, start: has ? state.chops[i] : 0, end: has ? (state.chops[i + 1] ?? dur) : 0 };
    });
  };

  const push = () => emit('state', structuredClone(state));

  const showChop = (name: string, duration: number, extra: Partial<SoratoState> = {}) => {
    state = {
      ...state,
      busy: false,
      loaded: true,
      mode: 'chop',
      name,
      duration,
      bpm: 92,
      bpmConfidence: 0.9,
      sync: { mode: state.sync.mode, sampleBpm: 92, detectedBpm: 92, overridden: false, hostBpm: 98, stretching: false, stretched: false },
      peaks: loopPeaks(),
      chops: [...loopChops].map((c) => (c / LOOP) * duration),
      ...extra,
    };
    assign();
    push();
  };

  return {
    getState: async () => structuredClone(state),
    browse: async () => {},
    loadDemo: async () => {
      source = null;
      state = { ...state, busy: true, error: '' };
      push();
      await new Promise((r) => setTimeout(r, 500));
      showChop('Demo loop.wav', LOOP, { isDemo: true, hasSource: false, candidates: [] });
    },
    loadDemoSong: async () => {
      state = { ...state, busy: true, error: '' };
      push();
      await new Promise((r) => setTimeout(r, 900));
      source = {
        duration: SONG,
        peaks: songPeaks(),
        candidates: [
          { start: 44.34, end: 54.76, score: 0.97, bars: 4, tags: ['Steady loop', 'Strong groove', 'Loud'] },
          { start: 18.24, end: 28.68, score: 0.85, bars: 4, tags: ['Steady loop', 'Loud'] },
          { start: 31.29, end: 41.74, score: 0.66, bars: 4, tags: ['Steady loop', 'Mellow'] },
          { start: 54.76, end: 65.19, score: 0.52, bars: 4, tags: [] },
        ],
      };
      state = {
        ...state,
        busy: false,
        loaded: true,
        mode: 'dig',
        name: 'Demo song.wav',
        isDemo: true,
        duration: SONG,
        bpm: 92,
        peaks: source.peaks,
        chops: [],
        hasSource: true,
        sourceName: 'Demo song.wav',
        sourceDuration: SONG,
        candidates: source.candidates,
      };
      assign();
      push();
    },
    preview: (a, b) => {
      mask |= PREVIEW_BIT;
      emit('meters', { mask, playhead: (a + (b - a) * 0.3) / (state.duration ?? SONG), step: -1, hostBpm: 98 } satisfies Meters);
    },
    stopPreview: () => {
      mask &= ~PREVIEW_BIT;
      emit('meters', { mask, playhead: -1, step: -1, hostBpm: 98 } satisfies Meters);
    },
    pickRegion: (a, b) => {
      mask &= ~PREVIEW_BIT;
      emit('meters', { mask, playhead: -1, step: -1, hostBpm: 98 } satisfies Meters);
      const m = (t: number) => `${Math.floor(t / 60)}:${String(Math.floor(t % 60)).padStart(2, '0')}`;
      showChop(`Demo song [${m(a)}-${m(b)}]`, b - a, { hasSource: true, regionStart: a, regionEnd: b, sourceName: 'Demo song.wav', candidates: source?.candidates ?? [] });
    },
    backToSong: () => {
      if (!source) return;
      state = { ...state, mode: 'dig', name: 'Demo song.wav', duration: source.duration, peaks: source.peaks, chops: [], candidates: source.candidates };
      assign();
      push();
    },
    triggerPad: (i, down) => {
      mask = down ? mask | (1 << i) : mask & ~(1 << i);
      emit('meters', { mask, playhead: down ? 0.4 : -1, step: -1, hostBpm: 98 } satisfies Meters);
    },
    setPad: (i, s) => {
      state.pads[i] = { ...state.pads[i], ...s } as SoratoState['pads'][number];
    },
    rechop: (n) => {
      state.chops = loopChops.slice(0, Math.max(1, Math.min(16, n))).map((c) => (c / LOOP) * (state.duration ?? LOOP));
      assign();
      push();
    },
    setChops: (c) => {
      state.chops = [...c].sort((a, b) => a - b);
      assign();
      push();
    },
    setSequence: (seq) => {
      state.seq = { ...state.seq, ...seq };
    },
    setSeqPlaying: (playing) => {
      state.seq = { ...state.seq, playing };
      push();
      if (!playing) emit('meters', { mask, playhead: -1, step: -1, hostBpm: 98 } satisfies Meters);
    },
    setSyncMode: (mode) => {
      state.sync = { ...state.sync, mode, stretched: mode === 2 };
      push();
    },
    setMono: (mono) => {
      state.mono = mono;
      push();
    },
    setKeyShift: (shift) => {
      state.key = { ...state.key, shift };
      push();
    },
    setSampleBpm: (b) => {
      const next = b > 0 ? b : state.sync.detectedBpm;
      state.sync = { ...state.sync, sampleBpm: next, overridden: b > 0 };
      push();
    },
    exportNow: async (o) => {
      await new Promise((r) => setTimeout(r, 300));
      const files = [...(o.chops ? state.chops.map((_, i) => `${String(i + 1).padStart(2, '0')} Chop ${i + 1}.wav`) : []), ...(o.loopMidi ? ['Loop.mid'] : []), ...(o.loopAudio ? ['Loop.wav'] : [])];
      return files.length ? { ok: true, folder: 'Documents\\Sorato\\Demo loop', files, error: '' } : { ok: false, folder: '', files: [], error: 'Nothing was exported. Pick at least one item.' };
    },
    revealFolder: () => {},
    undo: () => {},
    redo: () => {},
    uploadFile: async (_file, onProgress) => {
      for (let i = 1; i <= 4; i++) {
        await new Promise((r) => setTimeout(r, 120));
        onProgress?.(i / 4);
      }
    },
  };
}

export const backend: Backend = insideJuce ? juceBackend() : mockBackend();
