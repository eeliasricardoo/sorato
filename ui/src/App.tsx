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
  const [dragging, setDragging] = useState(false);
  const [upload, setUpload] = useState<{ name: string; pct: number } | null>(null);

  // Drop a file anywhere on the window to open it.
  useEffect(() => {
    const hasFiles = (e: DragEvent) => Array.from(e.dataTransfer?.types ?? []).includes('Files');
    const over = (e: DragEvent) => {
      if (!hasFiles(e)) return;
      e.preventDefault();
      setDragging(true);
    };
    const leave = (e: DragEvent) => {
      if (e.relatedTarget === null) setDragging(false);
    };
    const drop = async (e: DragEvent) => {
      if (!hasFiles(e)) return;
      e.preventDefault();
      setDragging(false);
      const file = e.dataTransfer?.files?.[0];
      if (!file) return;
      setUpload({ name: file.name, pct: 0 });
      try {
        await backend.uploadFile(file, (pct) => setUpload({ name: file.name, pct }));
      } finally {
        setUpload(null);
      }
    };
    window.addEventListener('dragover', over);
    window.addEventListener('dragleave', leave);
    window.addEventListener('drop', drop);
    return () => {
      window.removeEventListener('dragover', over);
      window.removeEventListener('dragleave', leave);
      window.removeEventListener('drop', drop);
    };
  }, []);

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

  const screen = !state.loaded ? (
    <StartScreen state={state} />
  ) : state.mode === 'dig' ? (
    <DigScreen state={state} meters={meters} />
  ) : (
    <MainScreen state={state} meters={meters} selected={selected} setSelected={setSelected} patchPad={patchPad} />
  );

  return (
    <>
      {screen}
      {(dragging || upload) && (
        <div className="drop-overlay" role="status">
          <div className="drop-card">
            {upload ? (
              <>
                <strong>Opening {upload.name}…</strong>
                <span className="caption">Copying the file into Sorato</span>
                <span className="meter">
                  <span style={{ width: `${Math.round(upload.pct * 100)}%` }} />
                </span>
              </>
            ) : (
              <>
                <strong>Drop to open</strong>
                <span className="caption">WAV, MP3, FLAC, AIFF or OGG</span>
              </>
            )}
          </div>
        </div>
      )}
    </>
  );
}
