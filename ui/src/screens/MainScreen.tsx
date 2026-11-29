import { useState } from 'react';
import { backend } from '../bridge';
import type { Meters, PadMode, PadState, SoratoState } from '../types';
import { PAD_KEYS, formatTime, padColor } from '../theme';
import { Banner, Button, Segmented, Slider } from '../components/Controls';
import { PadGrid } from '../components/PadGrid';
import { Waveform } from '../components/Waveform';

interface Props {
  state: SoratoState;
  meters: Meters;
  selected: number;
  setSelected: (i: number) => void;
  patchPad: (index: number, patch: Partial<Pick<PadState, 'mode' | 'pitch' | 'gain'>>) => void;
}

const MODES = [
  { value: 0 as PadMode, label: 'Hit' },
  { value: 1 as PadMode, label: 'Hold' },
  { value: 2 as PadMode, label: 'Loop' },
];

const COUNTS = [4, 8, 12, 16].map((n) => ({ value: n, label: String(n) }));

export function MainScreen({ state, meters, selected, setSelected, patchPad }: Props) {
  const [count, setCount] = useState(8);
  const [sensitivity, setSensitivity] = useState(0.5);
  const pad = state.pads[selected];
  const duration = state.duration ?? 0;
  const color = padColor(selected);

  return (
    <div className="screen main">
      <header className="topbar">
        <div className="logo">
          <span className="logo-dot" />
          sorato
        </div>
        <button className="sample-pill" onClick={() => void backend.browse()} title="Open another sound">
          <strong>{state.name}</strong>
          {state.bpm ? <span>{Math.round(state.bpm)} BPM</span> : null}
          <span>{formatTime(duration)}</span>
        </button>
        <div className="row">
          {state.hasSource && <Button onClick={() => backend.backToSong()}>◀ Back to the song</Button>}
          <Button onClick={() => void backend.browse()}>Open…</Button>
        </div>
      </header>

      {state.error && (
        <div className="banner-slot">
          <Banner tone="danger" title="Couldn't open that file">
            {state.error}
          </Banner>
        </div>
      )}

      <div className="body">
        <aside className="panel rail" aria-label="Layers">
          <span className="overline">Layers</span>
          {['Drums', 'Bass', 'Vocals', 'Other'].map((name) => (
            <div key={name} className="orb-slot" title="Separating instruments comes in a later version">
              <span className="orb disabled" />
              <span className="orb-name">{name}</span>
              <span className="orb-state">Soon</span>
            </div>
          ))}
        </aside>

        <section className="panel stage">
          <div className="stage-head">
            <div className="row">
              <h2>{state.chops.length} chops</h2>
              <Segmented items={COUNTS} value={count} onChange={setCount} />
            </div>
            <div className="row">
              <span className="caption">Fewer</span>
              <input
                className="mini-range"
                type="range"
                min={0}
                max={1}
                step={0.05}
                value={sensitivity}
                style={{ '--pct': `${sensitivity * 100}%` } as React.CSSProperties}
                onChange={(e) => setSensitivity(Number(e.target.value))}
              />
              <span className="caption">More</span>
              <Button disabled={state.busy} onClick={() => backend.rechop(count, sensitivity)}>
                Chop again
              </Button>
            </div>
          </div>
          <div className="stage-wave">
            <Waveform
              peaks={state.peaks ?? []}
              chops={state.chops}
              duration={duration}
              selected={selected}
              playhead={meters.playhead}
              playingMask={meters.mask}
              onSelect={setSelected}
              onAudition={(i, down) => backend.triggerPad(i, down)}
              onChopsChange={(c) => backend.setChops(c)}
            />
            {state.busy && <div className="busy">Finding chops…</div>}
          </div>
        </section>

        <aside className="panel inspector" aria-label="Selected pad">
          <div className="inspector-head">
            <span className="tag" style={{ background: color }}>
              {selected + 1}
            </span>
            <h2>{pad.assigned ? `Chop ${selected + 1}` : 'Empty pad'}</h2>
            <span className="caption">key {PAD_KEYS[selected].toUpperCase()}</span>
          </div>

          {pad.assigned ? (
            <>
              <Segmented items={MODES} value={pad.mode} onChange={(mode) => patchPad(selected, { mode })} />
              <p className="caption">
                {formatTime(pad.start)} – {formatTime(pad.end)} · {(pad.end - pad.start).toFixed(2)} s
              </p>
              <Slider label="Pitch" value={pad.pitch} min={-12} max={12} step={1} format={(v) => `${v > 0 ? '+' : ''}${v} st`} onChange={(pitch) => patchPad(selected, { pitch })} />
              <Slider label="Volume" value={pad.gain} min={0} max={1.5} step={0.01} format={(v) => `${Math.round(v * 100)}%`} onChange={(gain) => patchPad(selected, { gain })} />
              <p className="hint">
                <strong>Hit</strong> plays the whole chop. <strong>Hold</strong> plays while you hold the key. <strong>Loop</strong> repeats it.
              </p>
            </>
          ) : (
            <p className="hint">This pad has no chop yet. Pick a higher chop count, or drag a line on the waveform to make room.</p>
          )}
        </aside>
      </div>

      <PadGrid pads={state.pads} selected={selected} playingMask={meters.mask} onSelect={setSelected} onTrigger={(i, down) => backend.triggerPad(i, down)} />

      <footer className="footer">
        <span className="kbd">1–8</span>
        <span className="kbd">Q–I</span>
        <span className="caption">play the pads · click a chop to hear it · drag a chop line to move it</span>
        <span className="caption right">In FL Studio, the piano roll plays pads on notes C3–D#4 (MIDI 36–51).</span>
      </footer>
    </div>
  );
}
