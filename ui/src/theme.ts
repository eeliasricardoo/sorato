/** Same hues as the design system: pads 1-8 repeat for pads 9-16. */
export const PAD_COLORS = ['#E5484D', '#F0883E', '#F2C744', '#46B95A', '#2BB7B3', '#3B82F6', '#7C5CE6', '#D5489F'];

export const padColor = (index: number) => PAD_COLORS[index % PAD_COLORS.length];

/** Keys that play the pads, in pad order: 1-8 then Q-I. */
export const PAD_KEYS = ['1', '2', '3', '4', '5', '6', '7', '8', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i'];

export function formatTime(seconds: number): string {
  const s = Math.max(0, seconds);
  const m = Math.floor(s / 60);
  const rest = s - m * 60;
  return `${m}:${rest.toFixed(2).padStart(5, '0')}`;
}
