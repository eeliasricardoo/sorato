export type PadMode = 0 | 1 | 2; // Hit, Hold, Loop

export interface PadState {
  index: number;
  assigned: boolean;
  start: number; // seconds
  end: number;
  mode: PadMode;
  pitch: number; // semitones
  gain: number; // linear 0..1.5
}

/** A part of a song that Sorato suggests sampling. */
export interface Candidate {
  start: number; // seconds
  end: number;
  score: number; // 0..1
  bars: number;
  tags: string[];
}

export interface SoratoState {
  version: string;
  loaded: boolean;
  /** "dig": a whole song is open and Sorato suggests parts. "chop": a sound is open and chopped onto the pads. */
  mode: 'dig' | 'chop';
  busy: boolean;
  error: string;
  missingFile: boolean;
  missingPath: string;
  name?: string;
  isDemo?: boolean;
  duration?: number;
  bpm?: number;
  bpmConfidence?: number;
  peaks?: number[]; // [min0, max0, min1, max1, ...]
  chops: number[]; // start of each chop, seconds
  pads: PadState[];
  // when the sound being chopped is a part of a longer song
  hasSource: boolean;
  sourceName?: string;
  sourceDuration?: number;
  regionStart?: number;
  regionEnd?: number;
  candidates: Candidate[];
  seq: SeqState;
  tempo: number;
  canUndo: boolean;
  canRedo: boolean;
}

/** The loop pattern: one row of 0/1 per pad, one cell per 16th note. */
export interface SeqState {
  steps: number; // 16, 32 or 64
  swing: number; // 0..1
  pattern: number[][];
  playing: boolean; // Sorato's own clock is running (the host's play button also drives the loop)
}

export interface ExportResult {
  ok: boolean;
  folder: string;
  files: string[];
  error: string;
}

export interface Meters {
  mask: number; // bit i set = pad i is sounding; bit 16 = the song preview
  playhead: number; // 0..1, or -1 when silent
  step: number; // loop step being played, or -1
}

export const PREVIEW_BIT = 1 << 16;

export const emptyState: SoratoState = {
  version: '',
  loaded: false,
  mode: 'chop',
  busy: false,
  error: '',
  missingFile: false,
  missingPath: '',
  chops: [],
  hasSource: false,
  candidates: [],
  seq: { steps: 16, swing: 0, pattern: Array.from({ length: 16 }, () => Array(16).fill(0)), playing: false },
  tempo: 120,
  canUndo: false,
  canRedo: false,
  pads: Array.from({ length: 16 }, (_, index) => ({
    index,
    assigned: false,
    start: 0,
    end: 0,
    mode: 0,
    pitch: 0,
    gain: 1,
  })),
};
