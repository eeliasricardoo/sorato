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
