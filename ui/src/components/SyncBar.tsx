import { backend } from '../bridge';
import type { Meters, SoratoState } from '../types';
import { Button, Segmented } from './Controls';

const MODES = [
  { value: 0 as const, label: 'Off' },
  { value: 1 as const, label: 'Speed' },
  { value: 2 as const, label: 'Keep pitch' },
];

/** Tempo sync: play the sample at the FL Studio project's tempo. */
export function SyncBar({ state, meters }: { state: SoratoState; meters: Meters }) {
  const { sync } = state;
  const host = meters.hostBpm > 0 ? meters.hostBpm : sync.hostBpm;
  const hasHost = host > 0;
  const base = sync.sampleBpm;
  const ratio = hasHost && base > 0 ? host / base : 1;

  let status = '';
  if (sync.mode !== 0) {
    if (!hasHost) status = 'Waiting for a project tempo (FL Studio gives one when it is running)';
    else if (base <= 0) status = 'This sound has no clear tempo: set one below';
    else if (sync.mode === 1) status = `Pads play ${ratio >= 1 ? 'faster' : 'slower'}, ×${ratio.toFixed(2)} (pitch follows)`;
    else if (sync.stretching) status = 'Stretching…';
    else if (sync.stretched) status = `Stretched to the project tempo, ×${(base / host).toFixed(2)}, pitch kept`;
    else status = 'Already at the project tempo';
  }

  return (
    <div className="syncbar" aria-label="Tempo sync">
      <div className="row">
        <span className="overline">Tempo sync</span>
        <Segmented items={MODES} value={sync.mode} onChange={(m) => backend.setSyncMode(m)} />
      </div>

      <div className="row" title="The tempo Sorato found in this sound. Fix it when it is half or double.">
        <span className="caption">Sample</span>
        <strong className="bpm">{base > 0 ? `${base.toFixed(1)} BPM` : '—'}</strong>
        <Button kind="ghost" disabled={base <= 0} onClick={() => backend.setSampleBpm(base / 2)}>
          ½×
        </Button>
        <Button kind="ghost" disabled={base <= 0} onClick={() => backend.setSampleBpm(base * 2)}>
          2×
        </Button>
        {sync.overridden && (
          <Button kind="ghost" onClick={() => backend.setSampleBpm(0)}>
            Reset ({sync.detectedBpm.toFixed(1)})
          </Button>
        )}
      </div>

      <div className="row">
        <span className="caption">Project</span>
        <strong className="bpm">{hasHost ? `${host.toFixed(1)} BPM` : '—'}</strong>
      </div>

      {status && <span className="caption sync-status">{status}</span>}
    </div>
  );
}
