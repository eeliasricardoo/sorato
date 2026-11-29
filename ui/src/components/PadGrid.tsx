import type { PadState } from '../types';
import { PAD_KEYS, padColor } from '../theme';

interface Props {
  pads: PadState[];
  selected: number;
  playingMask: number;
  onSelect: (index: number) => void;
  onTrigger: (index: number, down: boolean) => void;
}

/** 16 pads in two rows of 8. Press with the mouse or the keys 1-8 and Q-I. */
export function PadGrid({ pads, selected, playingMask, onSelect, onTrigger }: Props) {
  return (
    <div className="pads">
      {pads.map((p) => {
        const color = padColor(p.index);
        const playing = (playingMask & (1 << p.index)) !== 0;
        const cls = ['pad', p.assigned ? 'assigned' : 'empty', playing ? 'playing' : '', p.index === selected ? 'selected' : ''].join(' ');
        return (
          <button
            key={p.index}
            className={cls}
            style={{ '--pad': color } as React.CSSProperties}
            onPointerDown={(e) => {
              e.currentTarget.setPointerCapture(e.pointerId);
              onSelect(p.index);
              onTrigger(p.index, true);
            }}
            onPointerUp={() => onTrigger(p.index, false)}
            onPointerCancel={() => onTrigger(p.index, false)}
          >
            <span className="pad-key">{PAD_KEYS[p.index].toUpperCase()}</span>
            <span className="pad-name">{p.assigned ? `Chop ${p.index + 1}` : 'Empty'}</span>
          </button>
        );
      })}
    </div>
  );
}
