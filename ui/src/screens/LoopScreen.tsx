import { useEffect, useState } from 'react';
import { backend } from '../bridge';
import type { Meters, SeqState, SoratoState } from '../types';
import { padColor } from '../theme';
import { flipPattern } from '../flip';
import { Button, Segmented } from '../components/Controls';
import { SyncBar } from '../components/SyncBar';
import { TopBar } from '../components/TopBar';
import type { View } from '../components/TopBar';

interface Props {
  state: SoratoState;
  meters: Meters;
  view: View;
  setView: (v: View) => void;
  onExport: () => void;
  setSeq: (next: Pick<SeqState, 'steps' | 'swing' | 'pattern'>) => void;
}

const LENGTHS = [
  { value: 16, label: '1 bar' },
  { value: 32, label: '2 bars' },
  { value: 64, label: '4 bars' },
];

/** A grid of 16th notes for the pads. It plays in time with FL Studio, or on Sorato's own clock. */
export function LoopScreen({ state, meters, view, setView, onExport, setSeq }: Props) {
  const { steps, swing, pattern, playing } = state.seq;
  const assigned = state.pads.map((p) => p.assigned);
  const rows = state.pads.filter((p) => p.assigned);
  const hasPattern = pattern.some((r) => r.some((x) => x));
  const [paint, setPaint] = useState<0 | 1 | null>(null);

  useEffect(() => {
    const up = () => setPaint(null);
    window.addEventListener('pointerup', up);
    return () => window.removeEventListener('pointerup', up);
  }, []);

  const withPattern = (next: number[][], over: Partial<Pick<SeqState, 'steps' | 'swing'>> = {}) => setSeq({ steps, swing, pattern: next, ...over });

  const setCell = (pad: number, step: number, value: 0 | 1) => {
    if (pattern[pad]?.[step] === value) return;
    withPattern(pattern.map((row, i) => (i === pad ? row.map((x, s) => (s === step ? value : x)) : row)));
  };

  const changeLength = (n: number) => {
    // growing repeats what is there; shrinking keeps the start
    const next = pattern.map((row) => Array.from({ length: n }, (_, s) => row[s % steps] ?? 0));
    setSeq({ steps: n, swing, pattern: next });
  };

  const flip = () => withPattern(flipPattern(assigned, steps));
  const clear = () => withPattern(pattern.map((row) => row.map(() => 0)));

  return (
    <div className="screen loop">
      <TopBar state={state} view={view} setView={setView} onExport={onExport} />
      <SyncBar state={state} meters={meters} />

      <div className="loop-body">
        <section className="panel loop-panel">
          <div className="loop-head">
            <div className="row">
              <h2>Loop</h2>
              <Segmented items={LENGTHS} value={steps} onChange={changeLength} />
              <label className="swing">
                <span className="caption">Swing</span>
                <input
                  className="mini-range"
                  type="range"
                  min={0}
                  max={1}
                  step={0.05}
                  value={swing}
                  style={{ '--pct': `${swing * 100}%` } as React.CSSProperties}
                  onChange={(e) => withPattern(pattern, { swing: Number(e.target.value) })}
                />
                <span className="caption">{Math.round(swing * 100)}%</span>
              </label>
            </div>
            <div className="row">
              <span className="caption">{Math.round(state.tempo)} BPM</span>
              <Button kind={playing ? 'secondary' : 'primary'} onClick={() => backend.setSeqPlaying(!playing)}>
                {playing ? 'Stop' : 'Play loop'}
              </Button>
              <Button kind="ghost" onClick={clear} disabled={!hasPattern}>
                Clear
              </Button>
              <Button onClick={flip} disabled={rows.length === 0}>
                Flip it
              </Button>
            </div>
          </div>

          {rows.length === 0 ? (
            <div className="loop-empty">
              <strong>Nothing to play yet</strong>
              <span className="caption">Chop a sound first, then build a loop from its pads.</span>
              <Button onClick={() => setView('chop')}>Go to Chop</Button>
            </div>
          ) : (
            <div className="grid-wrap">
              <div className="step-grid" style={{ '--steps': steps } as React.CSSProperties} onPointerLeave={() => undefined}>
                {rows.map((p) => (
                  <div className="step-row" key={p.index}>
                    <span className="step-label">
                      <span className="dot" style={{ background: padColor(p.index) }} />
                      Chop {p.index + 1}
                    </span>
                    {Array.from({ length: steps }, (_, s) => {
                      const on = pattern[p.index]?.[s] === 1;
                      const cls = ['cell', on ? 'on' : '', s % 4 === 0 ? 'beat' : '', s % 16 === 0 ? 'bar' : '', meters.step === s ? 'now' : ''].join(' ');
                      return (
                        <button
                          key={s}
                          className={cls}
                          style={{ '--pad': padColor(p.index) } as React.CSSProperties}
                          aria-pressed={on}
                          onPointerDown={(e) => {
                            e.preventDefault();
                            const next = on ? 0 : 1;
                            setPaint(next);
                            setCell(p.index, s, next);
                            if (!on) backend.triggerPad(p.index, true), setTimeout(() => backend.triggerPad(p.index, false), 120);
                          }}
                          onPointerEnter={() => paint !== null && setCell(p.index, s, paint)}
                        />
                      );
                    })}
                  </div>
                ))}
              </div>

              {!hasPattern && (
                <div className="loop-card">
                  <strong>No beat yet</strong>
                  <span className="caption">Click steps to write one, or let Sorato write the first beat from your chops.</span>
                  <Button kind="primary" onClick={flip}>
                    Write a beat for me
                  </Button>
                </div>
              )}
            </div>
          )}
        </section>
      </div>

      <footer className="footer">
        <span className="caption">Click a step to turn it on · drag across to paint · the loop follows FL Studio’s play button (or Play loop here)</span>
        <span className="caption right">Drag a loop to the piano roll: Export › Loop as notes</span>
      </footer>
    </div>
  );
}
