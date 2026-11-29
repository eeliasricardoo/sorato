import * as Juce from '@juce-framework/webview';
import type { Meters, PadMode, SoratoState } from './types';
import { emptyState } from './types';

/** Everything the UI can ask the plugin to do. In a plain browser (npm run dev) a small fake backend answers instead. */

// Importing the JUCE package creates an empty placeholder `window.__JUCE__` in a normal browser,
// so "am I inside the plugin?" means "did the plugin register its native functions?".
export const insideJuce =
  typeof window !== 'undefined' && window.__JUCE__?.initialisationData?.__juce__functions?.includes('getState') === true;

export interface Backend {
  getState(): Promise<SoratoState>;
  browse(): Promise<void>;
  loadDemo(): Promise<void>;
  triggerPad(index: number, down: boolean, velocity?: number): void;
  setPad(index: number, settings: { mode?: PadMode; pitch?: number; gain?: number }): void;
  rechop(maxChops: number, sensitivity: number): void;
  setChops(starts: number[]): void;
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
  const triggerPad = fn('triggerPad');
  const setPad = fn('setPad');
  const rechop = fn('rechop');
  const setChops = fn('setChops');

  return {
    getState: async () => (await getState()) as SoratoState,
    browse: async () => void (await browse()),
    loadDemo: async () => void (await loadDemo()),
    triggerPad: (i, down, v = 1) => void triggerPad(i, down, v),
    setPad: (i, s) => void setPad(i, s),
    rechop: (n, s) => void rechop(n, s),
    setChops: (c) => void setChops(c),
  };
}

// ---------------------------------------------------------------------------------------------
// Fake backend for working on the UI in a normal browser.
// ---------------------------------------------------------------------------------------------

const mockListeners = new Map<string, Set<Listener>>();
const emit = (name: string, payload: unknown) => mockListeners.get(name)?.forEach((l) => l(payload));

function mockBackend(): Backend {
  let state: SoratoState = structuredClone(emptyState);
  const DURATION = 5.217;
  const fakeChops = [0, 0.57, 1.04, 1.74, 2.45, 3.13, 3.76, 4.49];
  let mask = 0;

  const makePeaks = () => {
    const out: number[] = [];
    for (let i = 0; i < 1600; i++) {
      const t = i / 1600;
      const beat = (t * 8) % 1;
      const env = Math.exp(-beat * 4) * (0.5 + 0.5 * Math.abs(Math.sin(i * 0.37)));
      out.push(-Math.min(1, env), Math.min(1, env));
    }
    return out;
  };

  const assign = () => {
    state.pads = state.pads.map((p, i) => {
      const has = i < state.chops.length;
      return {
        ...p,
        assigned: has,
        start: has ? state.chops[i] : 0,
        end: has ? (state.chops[i + 1] ?? DURATION) : 0,
      };
    });
  };

  const push = () => emit('state', structuredClone(state));

  return {
    getState: async () => structuredClone(state),
    browse: async () => {},
    loadDemo: async () => {
      state = { ...state, busy: true };
      push();
      await new Promise((r) => setTimeout(r, 700));
      state = {
        ...state,
        busy: false,
        loaded: true,
        name: 'Demo loop.wav',
        isDemo: true,
        duration: DURATION,
        bpm: 92,
        bpmConfidence: 0.8,
        peaks: makePeaks(),
        chops: [...fakeChops],
      };
      assign();
      push();
    },
    triggerPad: (i, down) => {
      mask = down ? mask | (1 << i) : mask & ~(1 << i);
      emit('meters', { mask, playhead: down ? 0.4 : -1 } satisfies Meters);
    },
    setPad: (i, s) => {
      state.pads[i] = { ...state.pads[i], ...s } as SoratoState['pads'][number];
    },
    rechop: (n) => {
      state.chops = fakeChops.slice(0, Math.max(1, Math.min(16, n)));
      assign();
      push();
    },
    setChops: (c) => {
      state.chops = [...c].sort((a, b) => a - b);
      assign();
      push();
    },
  };
}

export const backend: Backend = insideJuce ? juceBackend() : mockBackend();
