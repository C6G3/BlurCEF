"use strict";
// The object BlurCef comes from the plugin: call() runs a function of test_html_menu.lua, on() hears about the car, hide() closes the window. In an ordinary
// browser there is no such object. Then the page plays alone, so you can work on it without the game.
const game = window.BlurCef ?? { call: async () => true, on() {}, hide() {} };

const by = id => document.getElementById(id);
const write = (element, text) => {
    if (element.textContent !== text)
        element.textContent = text;
};

const frame = by("window"), WIDTH = 600, HEIGHT = 430;
const liquid = new Liquid(WIDTH, HEIGHT, 178);
const painter = new Painter(liquid, by("back"), by("front"));

// Buttons that float -------------------------------------------------------------------------------

const buttons = [...document.querySelectorAll(".floating")].map((element, i, all) => (
    { element, home: WIDTH * (i + 0.5) / all.length, thing: liquid.float(element.offsetWidth, element.offsetHeight, WIDTH * (i + 0.5) / all.length, 60 + 30 * (i % 2)) }));

// They fall into the window again.
const refill = () => {
    for (const { thing, home } of buttons)
        if (thing.isLost)
            Object.assign(thing, { x: home, y: -60, right: 0, down: 0, angle: any(-0.4, 0.4), spin: 0, isLost: false });
};
by("refill").addEventListener("click", refill);

let silence = 0;
const say = text => {
    write(by("message"), text);
    clearTimeout(silence);
    silence = setTimeout(() => write(by("message"), ""), 3500);
};
// Runs a function of test_html_menu.lua. What goes wrong there stands at the top of the window.
const run = async name => {
    try {
        return await game.call(name);
    } catch (error) {
        say(error.message.replace(/^[^:]+:\d+: /, ""));
    }
};
for (const { element } of buttons)
    element.addEventListener("click", async () => element.classList.toggle("on", await run(element.dataset.run) === true));

const refresh = async () => {
    const state = await run("state");
    for (const { element } of buttons)
        element.classList.toggle("on", state?.[element.dataset.run] === true);
};
document.addEventListener("visibilitychange", () => document.hidden || refresh());
if (window.BlurCef)
    refresh();

// The car ------------------------------------------------------------------------------------------

let corner = 0;     // how hard the car pushes to the right, in g. The liquid feels that, too
game.on("car", car => {
    write(by("speed").firstElementChild, (car.speed * 3.6).toFixed(0));
    corner = between(-1.5, car.g?.[0] ?? 0, 1.5);
});

// The window ---------------------------------------------------------------------------------------
// It follows the pointer like something on a stiff spring. So one knows at any time how hard it speeds up, and that is what the liquid feels.

const STIFF = 45;   // per second
const FEEL = 0.35;   // how much of that the liquid feels. With all of it, every quick move would empty the window
const saved = JSON.parse(localStorage.getItem("test_html_menu place") ?? "null") ?? [innerWidth - WIDTH - 80, 150];
const inside = ([x, y]) => [between(0, x, innerWidth - WIDTH), between(0, y, innerHeight - HEIGHT)];   // it can't leave the screen
let aim = inside(saved), place = [...aim], speed = [0, 0], push = [0, 0];

frame.addEventListener("pointerdown", down => {
    if (down.target.closest("button"))
        return;
    const [x, y] = aim;
    const pull = event => aim = inside([x + event.clientX - down.clientX, y + event.clientY - down.clientY]);
    frame.setPointerCapture(down.pointerId);
    frame.addEventListener("pointermove", pull);
    frame.addEventListener("lostpointercapture", () => {
        frame.removeEventListener("pointermove", pull);
        localStorage.setItem("test_html_menu place", JSON.stringify(aim));
    }, { once: true });
});

const follow = seconds => {
    const before = [...speed];
    for (let left = seconds; left > 0; left -= STEP)
        for (const i of [0, 1]) {
            speed[i] += (STIFF * STIFF * (aim[i] - place[i]) - 2 * STIFF * speed[i]) * Math.min(left, STEP);
            place[i] += speed[i] * Math.min(left, STEP);
        }
    push = speed.map((now, i) => (now - before[i]) / seconds);
};

let last = 0, wasDrawn = false;
const tick = now => {
    requestAnimationFrame(tick);
    const seconds = Math.min((now - last) / 1000, 0.05), isCalm = liquid.energy() < 12 && liquid.drops.length === 0;
    if (seconds <= 0 || (isCalm && wasDrawn && aim.every((value, i) => Math.abs(value - place[i]) < 0.5))) {
        wasDrawn = false;       // while it is calm, every second picture is enough
        return;
    }
    wasDrawn = true;
    last = now;
    follow(seconds);
    liquid.flow[1 + Math.floor(Math.random() * (COLUMNS - 1))] += any(-26, 26);     // it is never quite still
    liquid.step(seconds, FEEL * (push[0] + corner * GRAVITY), FEEL * push[1]);
    painter.draw(seconds, now / 1000);
    frame.style.transform = `translate(${place[0].toFixed(1)}px, ${place[1].toFixed(1)}px)`;
    let lost = 0;
    for (const { element, thing } of buttons) {
        lost += thing.isLost ? 1 : 0;
        const isGone = thing.isLost && thing.y > innerHeight + 100;
        element.style.display = isGone ? "none" : "";
        if (!isGone)
            element.style.transform = `translate(${(thing.x - thing.width / 2).toFixed(1)}px, ${(thing.y - thing.height / 2).toFixed(1)}px) rotate(${thing.angle.toFixed(3)}rad)`;
    }
    by("refill").classList.toggle("wanted", lost > 0);
};
requestAnimationFrame(now => {
    last = now;
    tick(now + 1);
});

by("close").addEventListener("click", () => game.hide());
