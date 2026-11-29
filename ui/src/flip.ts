/** Writes a first beat from the chops with simple rules (no model): kick on the one, backbeat, steady hats, sparse extras. */
export function flipPattern(assigned: boolean[], steps: number, busy = 0.5): number[][] {
  const rows: number[][] = Array.from({ length: assigned.length }, () => Array(steps).fill(0));
  const bars = Math.max(1, Math.round(steps / 16));
  const chance = (p: number) => Math.random() < p;

  assigned.forEach((on, pad) => {
    if (!on) return;
    for (let bar = 0; bar < bars; bar++) {
      const o = bar * 16;
      if (pad === 0) {
        // kick: the one, the "and of two", and a pickup that changes from bar to bar
        rows[pad][o] = 1;
        rows[pad][o + 10] = 1;
        if (chance(0.3 + busy * 0.5)) rows[pad][o + 6] = 1;
        if (chance(0.2 + busy * 0.4)) rows[pad][o + 14] = 1;
      } else if (pad === 1) {
        // snare: beats two and four
        rows[pad][o + 4] = 1;
        rows[pad][o + 12] = 1;
        if (chance(busy * 0.35)) rows[pad][o + 15] = 1;
      } else if (pad === 2) {
        // hat: every other 16th, thinner when the beat is calm
        for (let s = 0; s < 16; s += 2) rows[pad][o + s] = 1;
        for (let s = 1; s < 16; s += 2) if (chance(busy * 0.4)) rows[pad][o + s] = 1;
      } else if (chance(0.55 + busy * 0.3)) {
        // everything else: one or two hits somewhere off the beat
        const hits = 1 + (chance(busy) ? 1 : 0);
        for (let h = 0; h < hits; h++) rows[pad][o + Math.floor(Math.random() * 16)] = 1;
      }
    }
  });

  return rows;
}
