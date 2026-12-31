"use strict";
// How the liquid moves, and what floats on it. This file knows nothing about the page or the game, so you can use it in your own pages.
//
// Seen from the side the liquid is a row of thin columns, and it flows from a column that is higher to one that is lower. When the window speeds up to the
// right, everything in it stays behind. For the liquid that is as if something pushed it to the left. All lengths are in px, all times in seconds. x goes to
// the right and y down, from the top left corner of the window.

const GRAVITY = 3000;
const COLUMNS = 100;
const STEP = 1 / 480;       // with a longer step a wave could jump over a whole column
const FASTEST = 1500;
const LIGHT = 0.5;          // a floating thing weighs half as much as the liquid it pushes aside, so half of it looks out
const MOST_DROPS = 160;

const between = (least, value, most) => Math.max(least, Math.min(value, most));
const any = (least, most) => least + Math.random() * (most - least);

class Liquid {
    constructor(width, height, level) {
        Object.assign(this, { width, height, level, cell: width / COLUMNS, drops: [], things: [] });
        this.depth = new Float32Array(COLUMNS).fill(level);
        this.before = Float32Array.from(this.depth);
        this.rise = new Float32Array(COLUMNS);      // how fast the surface goes up
        this.flow = new Float32Array(COLUMNS + 1);  // how fast it runs from column i - 1 to column i. The walls are the first and the last one
    }

    column(x) { return between(0, Math.floor(x / this.cell), COLUMNS - 1); }
    surface(x) { return this.height - this.depth[this.column(x)]; }
    slope(x, reach) { return (this.surface(x - reach) - this.surface(x + reach)) / (2 * reach); }  // more than 0: it is higher on the right
    energy() { return this.flow.reduce((sum, speed) => sum + Math.abs(speed), 0) / COLUMNS; }

    // right, down: how hard the window speeds up in these directions.
    step(seconds, right, down) {
        seconds = Math.min(seconds, 0.05);
        const weight = Math.max(GRAVITY - down, 0.1 * GRAVITY);
        for (let left = seconds; left > 0; left -= STEP)
            this.#run(Math.min(left, STEP), right, weight);
        for (let i = 0; i < COLUMNS; ++i) {
            this.rise[i] = (this.depth[i] - this.before[i]) / seconds;
            this.before[i] = this.depth[i];
        }
        this.#spill();
        for (const drop of this.drops)
            this.#fall(drop, seconds, right, down);
        this.drops = this.drops.filter(drop => !drop.isGone);
        for (let left = seconds; left > 0; left -= 4 * STEP)
            for (const thing of this.things)
                this.#carry(thing, Math.min(left, 4 * STEP), right, GRAVITY - down);
        this.#keepApart();
    }

    #run(seconds, right, weight) {
        const { depth, flow, cell } = this, calm = Math.exp(-0.9 * seconds);
        for (let i = 1; i < COLUMNS; ++i)
            flow[i] = between(-FASTEST, (flow[i] - (weight * (depth[i] - depth[i - 1]) / cell + right) * seconds) * calm, FASTEST);
        for (let i = 1; i < COLUMNS; ++i) {
            const from = depth[flow[i] > 0 ? i - 1 : i];
            const higher = depth[i - 1] - depth[i], isSteep = Math.abs(higher) > 1.6 * cell;
            const amount = between(-0.4 * from, flow[i] * from * seconds / cell, 0.4 * from) + (isSteep ? 0.2 : 0.012) * higher; // a steep wave breaks
            depth[i - 1] -= amount;
            depth[i] += amount;
        }
    }

    // What goes over the edge of the window flies away in drops, and high waves at the walls throw some, too. What is lost comes back slowly.
    #spill() {
        const { depth, height, level, rise } = this;
        let all = 0;
        for (let i = 0; i < COLUMNS; ++i) {
            const tooMuch = depth[i] - height;
            if (tooMuch > 0) {
                depth[i] = height;
                this.#splash(i, Math.min(1 + tooMuch / 6, 4), any(250, 650));
            } else if (rise[i] > 800 && depth[i] > 1.2 * level && Math.random() < 0.10)
                this.#splash(i, 1, rise[i] * any(0.5, 0.8));
            all += depth[i];
        }
        const missing = level - all / COLUMNS;
        for (let i = 0; i < COLUMNS; ++i)
            depth[i] += 0.01 * missing;
    }

    #splash(column, count, speed) {
        const side = column < COLUMNS / 2 ? -1 : 1, isAtWall = column < 6 || column > COLUMNS - 7;
        for (; count >= 1 && this.drops.length < MOST_DROPS; --count)
            this.drops.push({ x: (column + 0.5) * this.cell, y: this.height - this.depth[column] - 4, right: (isAtWall ? side * any(20, 260) : any(-160, 160)), down: -speed, size: any(2.5, 7.5) });
    }

    #fall(drop, seconds, right, down) {
        const wasInside = drop.x > 0 && drop.x < this.width;
        drop.right -= right * seconds;
        drop.down += (GRAVITY - down) * seconds;
        drop.x += drop.right * seconds;
        drop.y += drop.down * seconds;
        const isInside = drop.x > 0 && drop.x < this.width;
        if (wasInside && !isInside && drop.y > 0) {         // against the glass
            drop.x = between(1, drop.x, this.width - 1);
            drop.right *= -0.3;
        } else if (isInside && drop.y > Math.max(this.surface(drop.x), 0)) {
            this.depth[this.column(drop.x)] += drop.size * 0.8;
            drop.isGone = true;
        } else if (drop.y > this.height + 900)
            drop.isGone = true;
    }

    // What floats --------------------------------------------------------------------------------------

    // x, y: its middle.
    float(width, height, x, y) {
        const thing = { width, height, x, y, right: 0, down: 0, angle: any(-0.2, 0.2), spin: 0, isLost: false };
        this.things.push(thing);
        return thing;
    }

    #carry(thing, seconds, right, weight) {
        const surface = this.surface(thing.x), low = thing.y + thing.height / 2;
        const under = thing.isLost ? 0 : between(0, (low - surface) / thing.height, 1);   // how much of it is in the liquid
        const slope = between(-1.5, this.slope(thing.x, thing.width / 2), 1.5), push = under / LIGHT, column = this.column(thing.x);
        thing.right += (-right - weight * slope * push + (this.flow[column] - thing.right) * 5 * under) * seconds;
        thing.down += (weight * (1 - push) + (-this.rise[column] - thing.down) * 9 * under) * seconds;
        thing.spin += ((-Math.atan(slope) - thing.angle) * 130 - thing.spin * 10) * under * seconds;
        thing.x += thing.right * seconds;
        thing.y += thing.down * seconds;
        thing.angle += thing.spin * seconds;
        if (thing.isLost)
            return;
        const half = thing.width / 2;
        if (low < 0) {      // it flies above the window, where there is no glass
            if (thing.x < -0.2 * half || thing.x > this.width + 0.2 * half) {
                thing.isLost = true;
                thing.spin += Math.sign(thing.right) * any(2, 6);
            }
        } else if (thing.x < half || thing.x > this.width - half) {     // against the glass
            thing.x = between(half, thing.x, this.width - half);
            thing.right *= -0.35;
        }
        if (low > this.height) {
            thing.y = this.height - thing.height / 2;
            thing.down *= -0.2;
        }
    }

    // Two things can't be in the same place. (The glass still holds them: see above.)
    #keepApart() {
        for (const [i, one] of this.things.entries())
            for (const other of this.things.slice(i + 1)) {
                if (one.isLost || other.isLost)
                    continue;
                const besides = other.x - one.x, below = other.y - one.y;
                const tooNear = (one.width + other.width) / 2 + 4 - Math.abs(besides), tooClose = 0.8 * (one.height + other.height) / 2 - Math.abs(below);
                if (tooNear <= 0 || tooClose <= 0)
                    continue;
                if (tooNear < 3 * tooClose) {
                    const move = 0.25 * tooNear * (besides < 0 ? -1 : 1), speed = (one.right + other.right) / 2;
                    one.x -= move;
                    other.x += move;
                    one.right += 0.4 * (speed - one.right) - move;
                    other.right += 0.4 * (speed - other.right) + move;
                } else {
                    const move = 0.25 * tooClose * (below < 0 ? -1 : 1);
                    one.y -= move;
                    other.y += move;
                }
            }
    }
}
