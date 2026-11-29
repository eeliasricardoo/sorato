import { useEffect, useRef, useState } from 'react';
import type { Candidate } from '../types';
import { formatTime } from '../theme';

export interface Region {
  start: number;
  end: number;
  /** index of the suggested part, or null for a part the user dragged out */
  index: number | null;
}

interface Props {
  peaks: number[];
  duration: number;
  candidates: Candidate[];
  selected: Region | null;
  playhead: number; // 0..1, -1 hidden
  playing: boolean;
  onSelect: (region: Region) => void;
}

const MIN_DRAG_SECONDS = 1;

/** The whole song. Suggested parts are boxes on it: click one to hear it, or drag anywhere to pick your own part. */
export function SongOverview({ peaks, duration, candidates, selected, playhead, playing, onSelect }: Props) {
  const wrap = useRef<HTMLDivElement>(null);
  const canvas = useRef<HTMLCanvasElement>(null);
  const [size, setSize] = useState({ w: 800, h: 200 });
  const [drag, setDrag] = useState<{ x0: number; x1: number } | null>(null);

  useEffect(() => {
    const el = wrap.current;
    if (!el) return;
    const ro = new ResizeObserver(() => setSize({ w: el.clientWidth, h: el.clientHeight }));
    ro.observe(el);
    setSize({ w: el.clientWidth, h: el.clientHeight });
    return () => ro.disconnect();
  }, []);

  useEffect(() => {
    const cv = canvas.current;
    if (!cv || duration <= 0) return;
    const dpr = window.devicePixelRatio || 1;
    cv.width = Math.round(size.w * dpr);
    cv.height = Math.round(size.h * dpr);
    const g = cv.getContext('2d');
    if (!g) return;
    g.setTransform(dpr, 0, 0, dpr, 0, 0);
    g.clearRect(0, 0, size.w, size.h);

    const W = size.w;
    const H = size.h;
    const rulerH = 22;
    const mid = (H - rulerH) / 2 + 6;
    const amp = (H - rulerH) / 2 - 22;
    const columns = peaks.length / 2;
    const xOf = (t: number) => (t / duration) * W;

    // suggested parts
    candidates.forEach((c, i) => {
      const x0 = xOf(c.start);
      const x1 = xOf(c.end);
      const isSel = selected?.index === i;
      g.fillStyle = isSel ? 'rgba(237,237,237,0.20)' : 'rgba(237,237,237,0.07)';
      g.fillRect(x0, 0, x1 - x0, H - rulerH);
      g.strokeStyle = isSel ? 'rgba(237,237,237,0.9)' : 'rgba(237,237,237,0.25)';
      g.lineWidth = 1;
      g.strokeRect(x0 + 0.5, 0.5, x1 - x0 - 1, H - rulerH - 1);
    });

    // waveform
    g.fillStyle = '#9b9b9b';
    for (let x = 0; x < W; x++) {
      const c0 = Math.floor((x / W) * columns);
      const c1 = Math.max(c0 + 1, Math.floor(((x + 1) / W) * columns));
      let lo = 0;
      let hi = 0;
      for (let c = c0; c < c1 && c < columns; c++) {
        lo = Math.min(lo, peaks[c * 2]);
        hi = Math.max(hi, peaks[c * 2 + 1]);
      }
      const y0 = mid - hi * amp;
      g.fillRect(x, y0, 1, Math.max(1, mid - lo * amp - y0));
    }

    // chosen part (suggested or dragged)
    const live = drag ? { start: (Math.min(drag.x0, drag.x1) / W) * duration, end: (Math.max(drag.x0, drag.x1) / W) * duration } : selected;
    if (live) {
      const x0 = xOf(live.start);
      const x1 = xOf(live.end);
      g.fillStyle = 'rgba(237,237,237,0.16)';
      g.fillRect(x0, 0, x1 - x0, H - rulerH);
      g.fillStyle = '#ededed';
      g.fillRect(x0, 0, 2, H - rulerH);
      g.fillRect(x1 - 2, 0, 2, H - rulerH);
    }

    // numbers on the suggested parts
    g.font = '600 11px Inter, system-ui, sans-serif';
    candidates.forEach((c, i) => {
      const label = String(i + 1);
      const w = g.measureText(label).width + 12;
      const x = xOf(c.start) + 6;
      g.fillStyle = '#ededed';
      g.beginPath();
      g.roundRect(x, 6, w, 18, 3);
      g.fill();
      g.fillStyle = '#0e0e0e';
      g.fillText(label, x + 6, 19);
    });

    // ruler
    const steps = [5, 10, 15, 30, 60, 120];
    const step = steps.find((s) => (s / duration) * W >= 70) ?? 120;
    g.fillStyle = '#666666';
    g.font = '500 10px Inter, system-ui, sans-serif';
    for (let t = 0; t <= duration; t += step) {
      const x = Math.round(xOf(t));
      g.fillRect(x, H - rulerH, 1, 5);
      g.fillText(formatTime(t).replace(/\.\d+$/, ''), x + 4, H - 6);
    }

    // playhead
    if (playing && playhead >= 0) {
      g.fillStyle = '#ededed';
      g.fillRect(Math.round(playhead * W), 0, 2, H - rulerH);
    }
  }, [peaks, duration, candidates, selected, size, drag, playhead, playing]);

  const localX = (e: React.PointerEvent) => Math.max(0, Math.min(size.w, e.clientX - (wrap.current?.getBoundingClientRect().left ?? 0)));

  const onPointerDown = (e: React.PointerEvent) => {
    (e.target as Element).setPointerCapture(e.pointerId);
    const x = localX(e);
    setDrag({ x0: x, x1: x });
  };

  const onPointerMove = (e: React.PointerEvent) => {
    if (drag) setDrag({ x0: drag.x0, x1: localX(e) });
  };

  const onPointerUp = () => {
    if (!drag) return;
    const dx = Math.abs(drag.x1 - drag.x0);
    setDrag(null);
    if (dx < 4) {
      // a click: pick the suggested part under the pointer
      const t = (drag.x0 / size.w) * duration;
      const i = candidates.findIndex((c) => t >= c.start && t <= c.end);
      if (i >= 0) onSelect({ start: candidates[i].start, end: candidates[i].end, index: i });
      return;
    }
    const a = (Math.min(drag.x0, drag.x1) / size.w) * duration;
    const b = (Math.max(drag.x0, drag.x1) / size.w) * duration;
    if (b - a >= MIN_DRAG_SECONDS) onSelect({ start: a, end: b, index: null });
  };

  return (
    <div ref={wrap} className="overview" onPointerDown={onPointerDown} onPointerMove={onPointerMove} onPointerUp={onPointerUp} onPointerCancel={onPointerUp}>
      <canvas ref={canvas} style={{ width: size.w, height: size.h }} />
    </div>
  );
}
