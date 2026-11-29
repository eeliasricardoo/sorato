import { backend } from '../bridge';
import type { SoratoState } from '../types';
import { formatTime } from '../theme';
import { Button, Segmented } from './Controls';

export type View = 'chop' | 'loop';

interface Props {
  state: SoratoState;
  view: View;
  setView: (v: View) => void;
  onExport: () => void;
}

const VIEWS = [
  { value: 'chop' as View, label: 'Chop' },
  { value: 'loop' as View, label: 'Loop' },
];

/** The bar at the top of the chop and loop screens. */
export function TopBar({ state, view, setView, onExport }: Props) {
  return (
    <header className="topbar">
      <div className="logo">
        <span className="logo-dot" />
        sorato
      </div>
      <button className="sample-pill" onClick={() => void backend.browse()} title="Open another sound">
        <strong>{state.name}</strong>
        {state.bpm ? <span>{Math.round(state.bpm)} BPM</span> : null}
        <span>{formatTime(state.duration ?? 0)}</span>
      </button>
      <Segmented items={VIEWS} value={view} onChange={setView} />
      <div className="row">
        {state.hasSource && <Button onClick={() => backend.backToSong()}>◀ Back to the song</Button>}
        <Button kind="ghost" disabled={!state.canUndo} onClick={() => backend.undo()}>
          Undo
        </Button>
        <Button kind="ghost" disabled={!state.canRedo} onClick={() => backend.redo()}>
          Redo
        </Button>
        <Button onClick={() => void backend.browse()}>Open…</Button>
        <Button kind="primary" onClick={onExport}>
          Export
        </Button>
      </div>
    </header>
  );
}
