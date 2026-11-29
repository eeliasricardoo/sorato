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

export interface SoratoState {
  version: string;
  loaded: boolean;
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
}

export interface Meters {
  mask: number; // bit i set = pad i is sounding
  playhead: number; // 0..1, or -1 when silent
}

export const emptyState: SoratoState = {
  version: '',
  loaded: false,
  busy: false,
  error: '',
  missingFile: false,
  missingPath: '',
  chops: [],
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
