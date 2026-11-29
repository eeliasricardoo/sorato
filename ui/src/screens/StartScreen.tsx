import { backend } from '../bridge';
import type { SoratoState } from '../types';
import { Banner, Button } from '../components/Controls';

/** Nothing loaded yet. Also shown when a project's sample file went missing. */
export function StartScreen({ state }: { state: SoratoState }) {
  return (
    <div className="screen start">
      <header className="topbar">
        <div className="logo">
          <span className="logo-dot" />
          sorato
        </div>
        <span className="version">{state.version && `v${state.version}`}</span>
      </header>

      <main className="start-body">
        <div className="dropzone">
          <div className="dropzone-icon" aria-hidden>
            <svg width="22" height="22" viewBox="0 0 16 16" fill="none" stroke="currentColor" strokeWidth="1.5" strokeLinecap="round" strokeLinejoin="round">
              <path d="M8 11V3M5 6l3-3 3 3M3 13h10" />
            </svg>
          </div>
          <h1>{state.busy ? 'Listening to your song…' : 'Open a song or a sound'}</h1>
          <p>
            {state.busy
              ? 'Finding the tempo and the best parts to sample. A full song takes about ten seconds.'
              : 'Drop in an old record and Sorato finds the best parts to sample. WAV, MP3, FLAC, AIFF or OGG. Everything stays on this computer.'}
          </p>
          {!state.busy && (
            <div className="row">
              <Button kind="primary" onClick={() => void backend.browse()}>
                Browse files
              </Button>
              <Button onClick={() => void backend.loadDemoSong()}>Try a demo song</Button>
              <Button kind="ghost" onClick={() => void backend.loadDemo()}>
                Try a demo loop
              </Button>
            </div>
          )}
        </div>

        {state.missingFile && (
          <Banner
            tone="warn"
            title="Can't find the sample for this project"
            action={
              <Button onClick={() => void backend.browse()}>Find the file</Button>
            }
          >
            It was moved or renamed after the project was saved: {state.missingPath}
          </Banner>
        )}

        {state.error && (
          <Banner tone="danger" title="Couldn't open that file" action={<Button onClick={() => void backend.browse()}>Browse files</Button>}>
            {state.error}
          </Banner>
        )}
      </main>
    </div>
  );
}
