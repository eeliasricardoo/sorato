import { useEffect, useRef, useState } from 'react';
import { backend } from './bridge';
import { PAD_KEYS } from './theme';
import { useSorato } from './useSorato';
import { DigScreen } from './screens/DigScreen';
import { MainScreen } from './screens/MainScreen';
import { StartScreen } from './screens/StartScreen';

export default function App() {
  const { state, meters, patchPad } = useSorato();
  const [selected, setSelected] = useState(0);
  const held = useRef(new Set<number>());

  // Computer keyboard plays the pads: 1-8 and Q-I.
  useEffect(() => {
    if (!state.loaded || state.mode !== 'chop') return;
    const typing = (t: EventTarget | null) => t instanceof HTMLElement && (t.tagName === 'INPUT' && (t as HTMLInputElement).type !== 'range');
    const down = (e: KeyboardEvent) => {
      if (e.repeat || e.ctrlKey || e.metaKey || e.altKey || typing(e.target)) return;
      const i = PAD_KEYS.indexOf(e.key.toLowerCase());
      if (i < 0 || held.current.has(i)) return;
      held.current.add(i);
      setSelected(i);
      backend.triggerPad(i, true);
    };
    const up = (e: KeyboardEvent) => {
      const i = PAD_KEYS.indexOf(e.key.toLowerCase());
      if (i < 0 || !held.current.has(i)) return;
      held.current.delete(i);
      backend.triggerPad(i, false);
    };
    const releaseAll = () => {
      held.current.forEach((i) => backend.triggerPad(i, false));
      held.current.clear();
    };
    window.addEventListener('keydown', down);
    window.addEventListener('keyup', up);
    window.addEventListener('blur', releaseAll);
    return () => {
      window.removeEventListener('keydown', down);
      window.removeEventListener('keyup', up);
      window.removeEventListener('blur', releaseAll);
      releaseAll();
    };
  }, [state.loaded, state.mode]);

  if (!state.loaded) return <StartScreen state={state} />;
  if (state.mode === 'dig') return <DigScreen state={state} meters={meters} />;
  return <MainScreen state={state} meters={meters} selected={selected} setSelected={setSelected} patchPad={patchPad} />;
}
