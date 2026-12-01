import type { ReactNode } from 'react';

export function Segmented<T extends string | number>({ items, value, onChange }: { items: { value: T; label: string }[]; value: T; onChange: (v: T) => void }) {
  return (
    <div className="segmented" role="group">
      {items.map((it) => (
        <button key={String(it.value)} className={it.value === value ? 'active' : ''} onClick={() => onChange(it.value)}>
          {it.label}
        </button>
      ))}
    </div>
  );
}

export function Slider({ label, value, min, max, step, format, onChange }: { label: string; value: number; min: number; max: number; step: number; format: (v: number) => string; onChange: (v: number) => void }) {
  const pct = ((value - min) / (max - min)) * 100;
  return (
    <label className="slider">
      <span className="slider-head">
        <span>{label}</span>
        <span className="slider-value">{format(value)}</span>
      </span>
      <input type="range" min={min} max={max} step={step} value={value} style={{ '--pct': `${pct}%` } as React.CSSProperties} onChange={(e) => onChange(Number(e.target.value))} />
    </label>
  );
}

export function Button({ children, kind = 'secondary', onClick, disabled }: { children: ReactNode; kind?: 'primary' | 'secondary' | 'ghost'; onClick?: () => void; disabled?: boolean }) {
  return (
    <button className={`btn ${kind}`} onClick={onClick} disabled={disabled}>
      {children}
    </button>
  );
}

export function Banner({ tone, title, children, action }: { tone: 'danger' | 'warn' | 'info' | 'success'; title: string; children?: ReactNode; action?: ReactNode }) {
  return (
    <div className={`banner ${tone}`} role="alert">
      <div className="banner-text">
        <strong>{title}</strong>
        {children && <span>{children}</span>}
      </div>
      {action}
    </div>
  );
}

export function Checkbox({ checked, onChange, label, hint, right }: { checked: boolean; onChange: (v: boolean) => void; label: string; hint?: string; right?: string }) {
  return (
    <button className={`check-row ${checked ? 'on' : ''}`} role="checkbox" aria-checked={checked} onClick={() => onChange(!checked)}>
      <span className="check-box">{checked ? '✓' : ''}</span>
      <span className="check-text">
        <strong>{label}</strong>
        {hint && <span className="caption">{hint}</span>}
      </span>
      {right && <span className="caption">{right}</span>}
    </button>
  );
}

/** A round knob: drag up/down (or use the wheel), double-click to reset. */
export function Knob({ label, value, min, max, def, format, onChange, bipolar = false }: { label: string; value: number; min: number; max: number; def: number; format: (v: number) => string; onChange: (v: number) => void; bipolar?: boolean }) {
  const norm = (value - min) / (max - min);
  const angle = -135 + norm * 270;
  const R = 17;
  const arc = (from: number, to: number) => {
    const p = (a: number) => [22 + R * Math.sin((a * Math.PI) / 180), 22 - R * Math.cos((a * Math.PI) / 180)];
    const [x1, y1] = p(from);
    const [x2, y2] = p(to);
    return `M${x1} ${y1} A${R} ${R} 0 ${Math.abs(to - from) > 180 ? 1 : 0} ${to > from ? 1 : 0} ${x2} ${y2}`;
  };
  const from = bipolar ? -135 + ((def - min) / (max - min)) * 270 : -135;
  const clamp = (v: number) => Math.min(max, Math.max(min, v));

  const onPointerDown = (e: React.PointerEvent<HTMLDivElement>) => {
    e.preventDefault();
    const el = e.currentTarget;
    el.setPointerCapture(e.pointerId);
    const y0 = e.clientY;
    const v0 = value;
    const move = (ev: PointerEvent) => onChange(clamp(v0 + ((y0 - ev.clientY) / 150) * (max - min)));
    const up = () => {
      el.removeEventListener('pointermove', move);
      el.removeEventListener('pointerup', up);
    };
    el.addEventListener('pointermove', move);
    el.addEventListener('pointerup', up);
  };

  return (
    <div
      className="knob"
      role="slider"
      tabIndex={0}
      aria-label={label}
      aria-valuemin={min}
      aria-valuemax={max}
      aria-valuenow={value}
      onPointerDown={onPointerDown}
      onDoubleClick={() => onChange(def)}
      onWheel={(e) => onChange(clamp(value - Math.sign(e.deltaY) * ((max - min) / 40)))}
      onKeyDown={(e) => {
        const d = (max - min) / 40;
        if (e.key === 'ArrowUp' || e.key === 'ArrowRight') onChange(clamp(value + d));
        if (e.key === 'ArrowDown' || e.key === 'ArrowLeft') onChange(clamp(value - d));
      }}
    >
      <svg width="44" height="44" viewBox="0 0 44 44" aria-hidden>
        <path d={arc(-135, 135)} className="knob-track" />
        {Math.abs(angle - from) > 1 && <path d={arc(Math.min(from, angle), Math.max(from, angle))} className="knob-value" />}
        <line x1="22" y1="22" x2={22 + 11 * Math.sin((angle * Math.PI) / 180)} y2={22 - 11 * Math.cos((angle * Math.PI) / 180)} className="knob-hand" />
      </svg>
      <span className="knob-value-text">{format(value)}</span>
      <span className="knob-label">{label}</span>
    </div>
  );
}

export function Toggle({ on, onChange, children, title }: { on: boolean; onChange: (v: boolean) => void; children: ReactNode; title?: string }) {
  return (
    <button className={`toggle ${on ? 'on' : ''}`} aria-pressed={on} title={title} onClick={() => onChange(!on)}>
      {children}
    </button>
  );
}
