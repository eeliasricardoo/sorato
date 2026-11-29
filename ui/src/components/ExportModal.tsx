import { useState } from 'react';
import { backend } from '../bridge';
import type { ExportResult, SoratoState } from '../types';
import { Banner, Button, Checkbox } from './Controls';

/** What to write to disk, and where it went. Everything is made on this computer. */
export function ExportModal({ state, onClose }: { state: SoratoState; onClose: () => void }) {
  const assigned = state.pads.filter((p) => p.assigned).length;
  const hasPattern = state.seq.pattern.some((row) => row.some((x) => x));
  const [chops, setChops] = useState(assigned > 0);
  const [loopMidi, setLoopMidi] = useState(hasPattern);
  const [loopAudio, setLoopAudio] = useState(hasPattern);
  const [busy, setBusy] = useState(false);
  const [result, setResult] = useState<ExportResult | null>(null);

  const count = (chops ? assigned : 0) + (loopMidi ? 1 : 0) + (loopAudio ? 1 : 0);

  const run = async () => {
    setBusy(true);
    try {
      setResult(await backend.exportNow({ chops, loopMidi, loopAudio }));
    } finally {
      setBusy(false);
    }
  };

  return (
    <div className="modal-scrim" onClick={onClose}>
      <div className="modal" role="dialog" aria-label="Export" onClick={(e) => e.stopPropagation()}>
        <div className="modal-head">
          <div>
            <h2 className="modal-title">Export</h2>
            <p className="caption">Everything is made on this computer. Nothing is uploaded.</p>
          </div>
          <Button kind="ghost" onClick={onClose}>
            Close
          </Button>
        </div>

        <div className="modal-list">
          <Checkbox checked={chops} onChange={setChops} label="Chops" hint={`${assigned} WAV files, one per pad`} right={assigned ? `${assigned} files` : 'none yet'} />
          <Checkbox checked={loopMidi} onChange={setLoopMidi} label="Loop as notes" hint="A MIDI clip for the piano roll (notes 36–51)" right={hasPattern ? '1 file' : 'no loop yet'} />
          <Checkbox checked={loopAudio} onChange={setLoopAudio} label="Loop as audio" hint="The loop played through your pads, as one WAV" right={hasPattern ? '1 file' : 'no loop yet'} />
        </div>

        {result && !result.ok && (
          <Banner tone="danger" title="Couldn't export">
            {result.error}
          </Banner>
        )}
        {result?.ok && (
          <Banner tone="success" title={`Exported ${result.files.length} files`} action={<Button onClick={() => backend.revealFolder(result.folder)}>Open folder</Button>}>
            Saved to {result.folder}
          </Banner>
        )}

        <div className="row">
          <Button kind="primary" disabled={busy || count === 0} onClick={() => void run()}>
            {busy ? 'Exporting…' : `Export ${count} ${count === 1 ? 'file' : 'files'}`}
          </Button>
          <Button kind="ghost" onClick={onClose}>
            {result?.ok ? 'Done' : 'Cancel'}
          </Button>
        </div>
      </div>
    </div>
  );
}
