import { useCallback, useEffect, useState } from 'react';
import { backend, onEvent } from './bridge';
import type { Meters, PadState, SoratoState } from './types';
import { emptyState } from './types';

/** Keeps the UI in sync with the plugin: full state when something is loaded or re-chopped, small meters 30x per second. */
export function useSorato() {
  const [state, setState] = useState<SoratoState>(emptyState);
  const [meters, setMeters] = useState<Meters>({ mask: 0, playhead: -1 });

  useEffect(() => {
    let alive = true;
    void backend.getState().then((s) => alive && setState(s));
    const offState = onEvent('state', (p) => setState(p as SoratoState));
    const offMeters = onEvent('meters', (p) => setMeters(p as Meters));
    return () => {
      alive = false;
      offState();
      offMeters();
    };
  }, []);

  /** Pad settings change while a slider moves: update the screen at once and tell the plugin. */
  const patchPad = useCallback((index: number, patch: Partial<Pick<PadState, 'mode' | 'pitch' | 'gain'>>) => {
    setState((s) => ({ ...s, pads: s.pads.map((p) => (p.index === index ? { ...p, ...patch } : p)) }));
    backend.setPad(index, patch);
  }, []);

  return { state, meters, patchPad };
}
