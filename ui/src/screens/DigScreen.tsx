import { useCallback, useEffect, useState } from 'react';
import { backend } from '../bridge';
import type { Meters, SoratoState } from '../types';
import { PREVIEW_BIT } from '../types';
import { formatTime } from '../theme';
import { Banner, Button } from '../components/Controls';
import { SongOverview } from '../components/SongOverview';
import type { Region } from '../components/SongOverview';

interface Props {
  state: SoratoState;
  meters: Meters;
}

const clock = (s: number) => formatTime(s).replace(/\.\d+$/, '');

/** A whole song is open. Sorato proposes its best parts; you hear them on loop and choose one to chop. */
export function DigScreen({ state, meters }: Props) {
  const duration = state.duration ?? 0;
  const beat = state.bpm && state.bpm > 0 ? 60 / state.bpm : 0.5;
  const [sel, setSel] = useState<Region | null>(null);
  const playing = (meters.mask & PREVIEW_BIT) !== 0;

  const choose = useCallback((r: Region) => {
    setSel(r);
    backend.preview(r.start, r.end);
  }, []);

  const toggle = useCallback(() => {
    if (!sel) return;
    if (playing) backend.stopPreview();
    else backend.preview(sel.start, sel.end);
  }, [sel, playing]);

  // move the chosen part by one beat (or its length by one beat) when the first beat is not where you hear the "one"
  const nudge = useCallback(
    (delta: number) => {
      if (!sel) return;
      const len = sel.end - sel.start;
      const start = Math.max(0, Math.min(duration - len, sel.start + delta));
      choose({ start, end: start + len, index: null });
    },
    [sel, duration, choose],
  );

  const chop = useCallback(() => {
    if (sel) backend.pickRegion(sel.start, sel.end);
  }, [sel]);

  useEffect(() => () => backend.stopPreview(), []);

  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      if (e.ctrlKey || e.metaKey || e.altKey) return;
      if (e.code === 'Space') {
        e.preventDefault();
        toggle();
      } else if (e.code === 'Enter') chop();
      else if (e.code === 'ArrowLeft') nudge(-beat);
      else if (e.code === 'ArrowRight') nudge(beat);
      else if (e.key >= '1' && e.key <= '8') {
        const c = state.candidates[Number(e.key) - 1];
        if (c) choose({ start: c.start, end: c.end, index: Number(e.key) - 1 });
      }
    };
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
  }, [toggle, chop, nudge, beat, choose, state.candidates]);

  const bars = sel ? (sel.end - sel.start) / (beat * 4) : 0;

  return (
    <div className="screen dig">
      <header className="topbar">
        <div className="logo">
          <span className="logo-dot" />
          sorato
        </div>
        <button className="sample-pill" onClick={() => void backend.browse()} title="Open another song">
          <strong>{state.name}</strong>
          {state.bpm ? <span>{Math.round(state.bpm)} BPM</span> : null}
          <span>{clock(duration)}</span>
        </button>
        <div className="row">
          <Button onClick={() => void backend.browse()}>Open another…</Button>
        </div>
      </header>

      {state.error && (
        <div className="banner-slot">
          <Banner tone="danger" title="Couldn't open that file">
            {state.error}
          </Banner>
        </div>
      )}

      <main className="dig-body">
        <div className="dig-head">
          <h1>{state.candidates.length > 0 ? `Sorato found ${state.candidates.length} good parts` : 'No clear loops found'}</h1>
          <p className="caption">
            {state.candidates.length > 0
              ? 'Click a part to hear it on loop. Or drag on the waveform to pick your own.'
              : 'This song has no steady beat Sorato can lock onto. Drag on the waveform to pick a part yourself.'}
          </p>
        </div>

        <section className="panel dig-wave">
          <SongOverview peaks={state.peaks ?? []} duration={duration} candidates={state.candidates} selected={sel} playhead={meters.playhead} playing={playing} onSelect={choose} />
        </section>

        <section className="cards" aria-label="Suggested parts">
          {state.candidates.map((c, i) => {
            const active = sel?.index === i;
            return (
              <button key={i} className={`card ${active ? 'active' : ''}`} onClick={() => choose({ start: c.start, end: c.end, index: i })}>
                <span className="card-num">{i + 1}</span>
                <span className="card-main">
                  <strong>
                    {clock(c.start)} – {clock(c.end)}
                  </strong>
                  <span className="caption">
                    {c.bars} bars · {(c.end - c.start).toFixed(1)} s
                  </span>
                </span>
                <span className="card-tags">
                  {c.tags.map((t) => (
                    <span key={t} className="chip-tag">
                      {t}
                    </span>
                  ))}
                </span>
                <span className="meter" title="How good a loop this is">
                  <span style={{ width: `${Math.round(c.score * 100)}%` }} />
                </span>
              </button>
            );
          })}
        </section>
      </main>

      <footer className="dig-bar">
        {sel ? (
          <>
            <Button onClick={toggle}>{playing ? 'Stop' : 'Play'}</Button>
            <div className="dig-sel">
              <strong>
                {clock(sel.start)} – {clock(sel.end)}
              </strong>
              <span className="caption">
                {(sel.end - sel.start).toFixed(1)} s{state.bpm ? ` · about ${bars.toFixed(1)} bars` : ''}
              </span>
            </div>
            <div className="row" title="Not starting on the 'one'? Move the part by one beat.">
              <Button kind="ghost" onClick={() => nudge(-beat)}>
                ◀ 1 beat
              </Button>
              <Button kind="ghost" onClick={() => nudge(beat)}>
                1 beat ▶
              </Button>
            </div>
            <span className="grow" />
            <Button kind="primary" onClick={chop} disabled={state.busy}>
              {state.busy ? 'Chopping…' : 'Chop this part'}
            </Button>
          </>
        ) : (
          <span className="caption">Nothing chosen yet. Pick a numbered part above.</span>
        )}
        <span className="caption right">
          <span className="kbd">Space</span> play · <span className="kbd">1–8</span> parts · <span className="kbd">←</span>
          <span className="kbd">→</span> 1 beat · <span className="kbd">Enter</span> chop
        </span>
      </footer>
    </div>
  );
}
