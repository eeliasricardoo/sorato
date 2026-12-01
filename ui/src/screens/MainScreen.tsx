import { useState } from 'react';
import { backend } from '../bridge';
import type { Meters, PadMode, PadPatch, SoratoState } from '../types';
import { PREVIEW_BIT } from '../types';
import { PAD_KEYS, formatTime, padColor } from '../theme';
import { SyncBar } from '../components/SyncBar';
import { TopBar } from '../components/TopBar';
import type { View } from '../components/TopBar';
import { Banner, Button, Knob, Segmented, Toggle } from '../components/Controls';
import { PadGrid } from '../components/PadGrid';
import { Waveform } from '../components/Waveform';

interface Props {
  state: SoratoState;
  meters: Meters;
  view: View;
  setView: (v: View) => void;
  onExport: () => void;
  selected: number;
  setSelected: (i: number) => void;
  patchPad: (index: number, patch: PadPatch) => void;
}

const MODES = [
  { value: 0 as PadMode, label: 'Hit' },
  { value: 1 as PadMode, label: 'Hold' },
  { value: 2 as PadMode, label: 'Loop' },
];

const VOICES = [
  { value: 0, label: 'Poly' },
  { value: 1, label: 'Mono' },
];

const COUNTS = [4, 8, 12, 16].map((n) => ({ value: n, label: String(n) }));

export function MainScreen({ state, meters, view, setView, onExport, selected, setSelected, patchPad }: Props) {
  const [count, setCount] = useState(8);
  const [sensitivity, setSensitivity] = useState(0.5);
  const pad = state.pads[selected];
  const duration = state.duration ?? 0;
  const color = padColor(selected);

  return (
    <div className="screen main">
      <TopBar state={state} view={view} setView={setView} onExport={onExport} />
      <SyncBar state={state} meters={meters} />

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
              <Toggle on={(meters.mask & PREVIEW_BIT) !== 0} onChange={(on) => (on ? backend.preview(0, duration) : backend.stopPreview())} title="Play the whole sample on a loop">
                {(meters.mask & PREVIEW_BIT) !== 0 ? '■ Stop' : '▶ Play sample'}
              </Toggle>
              <Segmented items={VOICES} value={state.mono ? 1 : 0} onChange={(v) => backend.setMono(v === 1)} />
              <div className="row-tools">
                <Button kind="ghost" onClick={() => backend.setKeyShift(Math.max(-12, state.key.shift - 1))}>−</Button>
                <Button kind="ghost" onClick={() => backend.setKeyShift(Math.min(12, state.key.shift + 1))}>+</Button>
              </div>
              {state.key.name && (
                <span className="key-chip" title={`Detected key (${Math.round(state.key.confidence * 100)}% sure)`}>
                  <span className="caption">Key</span> {state.key.name}
                  {state.key.shift !== 0 && <span className="caption">({state.key.shift > 0 ? '+' : ''}{state.key.shift})</span>}
                </span>
              )}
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
            {pad.assigned && (
              <button className={`star ${pad.favorite ? 'on' : ''}`} aria-pressed={pad.favorite} title="Favourite" onClick={() => patchPad(selected, { favorite: !pad.favorite })}>
                {pad.favorite ? '★' : '☆'}
              </button>
            )}
          </div>

          {pad.assigned ? (
            <>
              <Segmented items={MODES} value={pad.mode} onChange={(mode) => patchPad(selected, { mode })} />
              <p className="caption">
                {formatTime(pad.start)} – {formatTime(pad.end)} · {(pad.end - pad.start).toFixed(2)} s
              </p>
              <div className="knobs">
                <Knob label="Level" value={pad.gain} min={0} max={1.5} def={1} format={(v) => `${Math.round(v * 100)}%`} onChange={(gain) => patchPad(selected, { gain })} />
                <Knob label="Filter" value={pad.filter} min={-1} max={1} def={0} bipolar format={(v) => (Math.abs(v) < 0.02 ? 'off' : v < 0 ? `LP ${Math.round(-v * 100)}` : `HP ${Math.round(v * 100)}`)} onChange={(filter) => patchPad(selected, { filter })} />
                <Knob label="Attack" value={pad.attack} min={0.5} max={500} def={2} format={(v) => (v < 10 ? `${v.toFixed(1)} ms` : `${Math.round(v)} ms`)} onChange={(attack) => patchPad(selected, { attack })} />
                <Knob label="Release" value={pad.release} min={1} max={2000} def={8} format={(v) => (v < 1000 ? `${Math.round(v)} ms` : `${(v / 1000).toFixed(1)} s`)} onChange={(release) => patchPad(selected, { release })} />
                <Knob label="Key shift" value={pad.keyShift} min={-12} max={12} def={0} bipolar format={(v) => `${v > 0 ? '+' : ''}${Math.round(v)} st`} onChange={(keyShift) => patchPad(selected, { keyShift: Math.round(keyShift) })} />
                <Knob label="Stretch" value={pad.timePct} min={50} max={200} def={100} bipolar format={(v) => `${Math.round(v)}%`} onChange={(timePct) => patchPad(selected, { timePct: Math.round(timePct) })} />
                <Knob label="Tape" value={pad.pitch} min={-12} max={12} def={0} bipolar format={(v) => `${v > 0 ? '+' : ''}${Math.round(v)} st`} onChange={(pitch) => patchPad(selected, { pitch: Math.round(pitch) })} />
              </div>
              <div className="row-tools">
                <Toggle on={pad.reverse} onChange={(reverse) => patchPad(selected, { reverse })}>
                  Reverse
                </Toggle>
                <Button kind="ghost" onClick={() => patchPad(selected, { timePct: Math.max(50, pad.timePct / 2) })}>½</Button>
                <Button kind="ghost" onClick={() => patchPad(selected, { timePct: Math.min(200, pad.timePct * 2) })}>×2</Button>
              </div>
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
