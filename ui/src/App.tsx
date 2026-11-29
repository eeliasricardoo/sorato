import { useEffect, useRef, useState } from 'react';
import { backend } from './bridge';
import { PAD_KEYS } from './theme';
import { useSorato } from './useSorato';
import { DigScreen } from './screens/DigScreen';
import { ExportModal } from './components/ExportModal';
import type { View } from './components/TopBar';
import { LoopScreen } from './screens/LoopScreen';
import { MainScreen } from './screens/MainScreen';
import { StartScreen } from './screens/StartScreen';

export default function App() {
  const { state, meters, patchPad, setSeq } = useSorato();
  const [selected, setSelected] = useState(0);
  const [view, setView] = useState<View>('chop');
  const [exporting, setExporting] = useState(false);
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

  // Undo and redo with the usual keys.
  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      if (!(e.ctrlKey || e.metaKey) || e.altKey) return;
      const k = e.key.toLowerCase();
      if (k === 'z' && !e.shiftKey) backend.undo();
      else if (k === 'y' || (k === 'z' && e.shiftKey)) backend.redo();
      else return;
      e.preventDefault();
    };
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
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
  ) : view === 'loop' ? (
    <LoopScreen state={state} meters={meters} view={view} setView={setView} onExport={() => setExporting(true)} setSeq={setSeq} />
  ) : (
    <MainScreen state={state} meters={meters} view={view} setView={setView} onExport={() => setExporting(true)} selected={selected} setSelected={setSelected} patchPad={patchPad} />
  );

  return (
    <>
      {screen}
      {exporting && state.loaded && state.mode === 'chop' && <ExportModal state={state} onClose={() => setExporting(false)} />}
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
