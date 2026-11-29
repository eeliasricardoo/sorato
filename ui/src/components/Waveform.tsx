import { useCallback, useEffect, useRef, useState } from 'react';
import { padColor } from '../theme';

interface Props {
  peaks: number[];
  chops: number[]; // start of each chop, seconds
  duration: number;
  selected: number;
  playhead: number; // 0..1, -1 = hidden
  playingMask: number;
  onSelect: (index: number) => void;
  onAudition: (index: number, down: boolean) => void;
  onChopsChange: (starts: number[]) => void;
}

const GRAB = 7; // px around a chop line that picks it up

/** Waveform with one coloured region per chop. Click a region to play it, drag a line to move it. */
export function Waveform({ peaks, chops, duration, selected, playhead, playingMask, onSelect, onAudition, onChopsChange }: Props) {
  const wrap = useRef<HTMLDivElement>(null);
  const canvas = useRef<HTMLCanvasElement>(null);
  const [size, setSize] = useState({ w: 600, h: 300 });
  const [drag, setDrag] = useState<{ index: number; value: number } | null>(null);
  const auditioning = useRef<number | null>(null);

  // Chops as drawn: while a line is being dragged, show its new position.
  const shown = drag ? chops.map((c, i) => (i === drag.index ? drag.value : c)) : chops;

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
    const mid = H / 2 + 8;
    const amp = H / 2 - 30;
    const columns = peaks.length / 2;
    const xOf = (t: number) => (t / duration) * W;

    // regions
    shown.forEach((start, i) => {
      const end = shown[i + 1] ?? duration;
      const x0 = xOf(start);
      const x1 = xOf(end);
      const col = padColor(i);
      g.fillStyle = col + (i === selected ? '38' : '1a');
      g.fillRect(x0, 0, x1 - x0, H);
      if (i === selected) {
        g.strokeStyle = col + 'aa';
        g.lineWidth = 1;
        g.strokeRect(x0 + 0.5, 0.5, x1 - x0 - 1, H - 1);
      }
      if (playingMask & (1 << i)) {
        g.fillStyle = col + '44';
        g.fillRect(x0, 0, x1 - x0, H);
      }
    });

    // waveform, one vertical line per pixel, coloured by the chop it belongs to
    let region = 0;
    for (let x = 0; x < W; x++) {
      const t = (x / W) * duration;
      while (region + 1 < shown.length && shown[region + 1] <= t) region++;
      const c0 = Math.floor((x / W) * columns);
      const c1 = Math.max(c0 + 1, Math.floor(((x + 1) / W) * columns));
      let lo = 0;
      let hi = 0;
      for (let c = c0; c < c1 && c < columns; c++) {
        lo = Math.min(lo, peaks[c * 2]);
        hi = Math.max(hi, peaks[c * 2 + 1]);
      }
      g.fillStyle = padColor(region);
      const y0 = mid - hi * amp;
      const y1 = mid - lo * amp;
      g.fillRect(x, y0, 1, Math.max(1, y1 - y0));
    }

    // chop lines and numbers
    shown.forEach((start, i) => {
      const x = Math.round(xOf(start));
      if (i > 0) {
        g.fillStyle = 'rgba(237,237,237,0.28)';
        g.fillRect(x, 0, 1, H);
      }
      const label = String(i + 1);
      g.font = '600 11px Inter, system-ui, sans-serif';
      const w = g.measureText(label).width + 12;
      g.fillStyle = padColor(i);
      g.beginPath();
      g.roundRect(x + 6, 6, w, 18, 3);
      g.fill();
      g.fillStyle = '#0e0e0e';
      g.fillText(label, x + 12, 19);
    });

    // playhead
    if (playhead >= 0) {
      g.fillStyle = '#ededed';
      g.fillRect(Math.round(playhead * W), 0, 2, H);
    }
  }, [peaks, shown, duration, size, selected, playhead, playingMask]);

  const regionAt = useCallback(
    (x: number) => {
      const t = (x / size.w) * duration;
      let r = 0;
      for (let i = 0; i < chops.length; i++) if (chops[i] <= t) r = i;
      return r;
    },
    [chops, duration, size.w],
  );

  const lineNear = useCallback(
    (x: number) => {
      for (let i = 1; i < chops.length; i++) {
        if (Math.abs((chops[i] / duration) * size.w - x) <= GRAB) return i;
      }
      return -1;
    },
    [chops, duration, size.w],
  );

  const localX = (e: React.PointerEvent) => e.clientX - (wrap.current?.getBoundingClientRect().left ?? 0);

  const onPointerDown = (e: React.PointerEvent) => {
    if (duration <= 0) return;
    (e.target as Element).setPointerCapture(e.pointerId);
    const x = localX(e);
    const line = lineNear(x);
    if (line > 0) {
      setDrag({ index: line, value: chops[line] });
      return;
    }
    const r = regionAt(x);
    onSelect(r);
    auditioning.current = r;
    onAudition(r, true);
  };

  const onPointerMove = (e: React.PointerEvent) => {
    const x = localX(e);
    if (drag) {
      const lo = (chops[drag.index - 1] ?? 0) + 0.02;
      const hi = (chops[drag.index + 1] ?? duration) - 0.02;
      const t = Math.min(hi, Math.max(lo, (x / size.w) * duration));
      setDrag({ index: drag.index, value: t });
    } else if (wrap.current) {
      wrap.current.style.cursor = lineNear(x) > 0 ? 'ew-resize' : 'pointer';
    }
  };

  const onPointerUp = () => {
    if (drag) {
      onChopsChange(chops.map((c, i) => (i === drag.index ? drag.value : c)));
      setDrag(null);
    }
    if (auditioning.current !== null) {
      onAudition(auditioning.current, false);
      auditioning.current = null;
    }
  };

  return (
    <div ref={wrap} className="waveform" onPointerDown={onPointerDown} onPointerMove={onPointerMove} onPointerUp={onPointerUp} onPointerCancel={onPointerUp}>
      <canvas ref={canvas} style={{ width: size.w, height: size.h }} />
    </div>
  );
}
