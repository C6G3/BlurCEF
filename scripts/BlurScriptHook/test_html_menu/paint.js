"use strict";
// Draws the liquid. There is no graphics card behind the pages, so it takes what is cheap: a glow is a few wide, thin lines on top of each other, and a drop
// is a small picture that is made once.

const ROOM = { left: 150, top: 190, right: 150, bottom: 300 };  // around the window, for drops that fly out of it

class Painter {
    constructor(liquid, back, front) {
        this.liquid = liquid;
        const { width, height } = liquid;
        const prepare = (canvas, left, top, wide, high) => {
            canvas.width = Math.round(wide * devicePixelRatio);
            canvas.height = Math.round(high * devicePixelRatio);
            canvas.style.cssText = `left: ${left}px; top: ${top}px; width: ${wide}px; height: ${high}px`;
            const picture = canvas.getContext("2d");
            picture.scale(devicePixelRatio, devicePixelRatio);
            picture.translate(-left, -top);                 // so that 0, 0 is the corner of the window everywhere
            return picture;
        };
        this.back = prepare(back, -ROOM.left, -ROOM.top, width + ROOM.left + ROOM.right, height + ROOM.top + ROOM.bottom);
        this.front = prepare(front, 0, 0, width, height);
        this.body = this.#colours(this.back, [[0, "rgba(125, 243, 255, 0.90)"], [0.16, "rgba(47, 168, 255, 0.86)"], [0.55, "rgba(72, 66, 255, 0.82)"], [1, "rgba(180, 60, 255, 0.88)"]]);
        this.veil = this.#colours(this.front, [[0, "rgba(125, 243, 255, 0.10)"], [0.3, "rgba(47, 168, 255, 0.38)"], [1, "rgba(120, 60, 255, 0.45)"]]);
        this.drop = this.#dropPicture();
        this.bubbles = Array.from({ length: 16 }, () => ({ x: any(20, width - 20), y: any(0, height), size: any(1.5, 5), speed: any(24, 70) }));
    }

    draw(seconds, time) {
        const { back, front } = this, { width, height } = this.liquid;
        back.clearRect(-ROOM.left, -ROOM.top, width + ROOM.left + ROOM.right, height + ROOM.top + ROOM.bottom);
        const shape = this.#shape(0), line = this.#line(0);
        back.fillStyle = this.body;
        back.fill(shape);
        back.globalCompositeOperation = "lighter";
        back.save();
        back.clip(shape);
        this.#light(back, time);
        this.#rise(back, seconds);
        back.restore();
        for (const [wide, colour] of [[20, "rgba(47, 168, 255, 0.10)"], [10, "rgba(80, 200, 255, 0.22)"], [3, "rgba(215, 252, 255, 0.95)"]]) {
            back.lineWidth = wide;
            back.strokeStyle = colour;
            back.stroke(line);
        }
        for (const { x, y, size } of this.liquid.drops)
            back.drawImage(this.drop, x - 2 * size, y - 2 * size, 4 * size, 4 * size);
        back.globalCompositeOperation = "source-over";

        front.clearRect(0, 0, width, height);
        front.fillStyle = this.veil;
        front.fill(this.#shape(9));
        front.lineWidth = 1.5;
        front.strokeStyle = "rgba(190, 248, 255, 0.45)";
        front.stroke(this.#line(9));
    }

    #colours(picture, stops) {
        const { height, level } = this.liquid, colours = picture.createLinearGradient(0, height - 1.15 * level, 0, height);
        for (const [place, colour] of stops)
            colours.addColorStop(place, colour);
        return colours;
    }

    // The surface, or a line so far below it.
    #line(below, path = new Path2D()) {
        const { depth, height, cell, width } = this.liquid, y = i => height - depth[i] + below;
        path.moveTo(0, y(0));
        for (let i = 0; i < COLUMNS - 1; ++i)
            path.quadraticCurveTo((i + 0.5) * cell, y(i), (i + 1) * cell, (y(i) + y(i + 1)) / 2);
        path.lineTo(width, y(COLUMNS - 1));
        return path;
    }

    // All that is under it, with the round corners of the window.
    #shape(below) {
        const { width, height } = this.liquid, round = 18, path = this.#line(below);
        path.lineTo(width, height - round);
        path.arcTo(width, height, width - round, height, round);
        path.lineTo(round, height);
        path.arcTo(0, height, 0, height - round, round);
        path.closePath();
        return path;
    }

    // Bands of light that move through it.
    #light(picture, time) {
        const { width, height } = this.liquid;
        for (const [part, wide, colour, speed] of [[0.28, 13, "rgba(125, 243, 255, 0.07)", 0.9], [0.52, 20, "rgba(200, 120, 255, 0.08)", -0.6], [0.78, 26, "rgba(255, 90, 220, 0.07)", 0.4]]) {
            picture.beginPath();
            for (let x = 12; x <= width - 12; x += 24) {
                const top = this.liquid.surface(x), y = top + part * (height - top) + 9 * Math.sin(x / 70 + time * speed * 2) + 6 * Math.sin(x / 31 - time * speed * 3);
                picture.lineTo(x, y);
            }
            picture.lineWidth = wide;
            picture.strokeStyle = colour;
            picture.stroke();
        }
    }

    #rise(picture, seconds) {
        const { width, height } = this.liquid;
        picture.fillStyle = "rgba(190, 248, 255, 0.30)";
        picture.beginPath();
        for (const bubble of this.bubbles) {
            bubble.y -= bubble.speed * seconds;
            bubble.x = between(8, bubble.x + this.liquid.flow[this.liquid.column(bubble.x)] * 0.5 * seconds, width - 8);
            if (bubble.y < this.liquid.surface(bubble.x) + 6)
                Object.assign(bubble, { x: any(20, width - 20), y: height - 6 });
            picture.moveTo(bubble.x + bubble.size, bubble.y);
            picture.arc(bubble.x, bubble.y, bubble.size, 0, 2 * Math.PI);
        }
        picture.fill();
    }

    #dropPicture() {
        const canvas = new OffscreenCanvas(48, 48), picture = canvas.getContext("2d"), colours = picture.createRadialGradient(24, 24, 0, 24, 24, 24);
        for (const [place, colour] of [[0, "rgba(235, 254, 255, 1)"], [0.35, "rgba(125, 243, 255, 0.95)"], [0.5, "rgba(47, 168, 255, 0.45)"], [1, "rgba(120, 60, 255, 0)"]])
            colours.addColorStop(place, colour);
        picture.fillStyle = colours;
        picture.fillRect(0, 0, 48, 48);
        return canvas;
    }
}
