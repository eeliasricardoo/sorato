import { useCallback, useEffect, useState } from 'react';
import { backend, onEvent } from './bridge';
import type { Meters, PadState, SeqState, SoratoState } from './types';
import { emptyState } from './types';

/** Keeps the UI in sync with the plugin: full state when something is loaded or re-chopped, small meters 30x per second. */
export function useSorato() {
  const [state, setState] = useState<SoratoState>(emptyState);
  const [meters, setMeters] = useState<Meters>({ mask: 0, playhead: -1, step: -1, hostBpm: 0 });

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

  /** The loop pattern changed: show it at once and send the whole pattern to the plugin. */
  const setSeq = useCallback((next: Pick<SeqState, 'steps' | 'swing' | 'pattern'>) => {
    setState((s) => ({ ...s, seq: { ...s.seq, ...next } }));
    backend.setSequence(next);
  }, []);

  return { state, meters, patchPad, setSeq };
}
