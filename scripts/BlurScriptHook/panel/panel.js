"use strict";
// The object BlurCef comes from the plugin. Its functions: call() runs one of panel.lua, on() hears about the car, hide() shuts the window.

const by = id => document.getElementById(id);
const write = (element, text) => {
    if (element.textContent !== text)
        element.textContent = text;
};

let silence = 0;
const say = text => {
    write(by("message"), text);
    clearTimeout(silence);
    silence = setTimeout(() => write(by("message"), ""), 3500);
};
// Runs a function of panel.lua. What goes wrong there stands in the title of the window.
const run = async (name, ...values) => {
    try {
        return await BlurCef.call(name, ...values);
    } catch (error) {
        say(error.message.replace(/^[^:]+:\d+: /, ""));
    }
};

// The car: the plugin tells its numbers as often as the game draws.
BlurCef.on("car", car => {
    write(by("speed").firstElementChild, (car.speed * 3.6).toFixed(0));
    write(by("gear"), car.gear > 0 ? String(car.gear) : car.gear < 0 ? "R" : "N");
    const revs = car.revLimit > 0 ? Math.min(car.revs / car.revLimit, 1) : 0;
    by("revs").firstElementChild.style.transform = `scaleX(${revs.toFixed(3)})`;
    by("revs").classList.toggle("high", revs > 0.92);
});

// Doors and lids.
for (const button of document.querySelectorAll("[data-part]"))
    button.addEventListener("click", async () => {
        const isOpen = await run("toggle", button.dataset.part);
        if (isOpen !== undefined)
            button.classList.toggle("on", isOpen);
    });

for (const button of document.querySelectorAll("[data-gift]"))
    button.addEventListener("click", () => run("give", button.dataset.gift));

// Sliders.
const slider = (id, describe, change) => {
    const input = by(id), output = input.parentElement.querySelector("output");
    const show = () => {
        write(output, describe(input.valueAsNumber));
        input.style.setProperty("--part", `${100 * (input.valueAsNumber - input.min) / (input.max - input.min)}%`);
    };
    input.addEventListener("input", () => {
        show();
        change(input.valueAsNumber);
    });
    return value => {
        input.value = value;
        show();
    };
};
const showTime = slider("time", value => `${value.toFixed(2)} x`, value => run("set_speed", value));
const showGravity = slider("gravity", value => `${value.toFixed(1)} m/s\u00b2`, value => run("set_gravity", -value));

const show = state => {
    if (!state)
        return;
    for (const button of document.querySelectorAll("[data-part]"))
        button.classList.toggle("on", Boolean(state.open[button.dataset.part]));
    showTime(state.speed);
    showGravity(-state.gravity);
};
const refresh = async () => show(await run("state"));
document.addEventListener("visibilitychange", () => document.hidden || refresh());
refresh();
by("reset").addEventListener("click", async () => show(await run("reset")));

by("talk").addEventListener("submit", event => {
    event.preventDefault();
    if (by("text").value)
        run("say", by("text").value);
    by("text").value = "";
});

// The window can be pulled around by its title, and stays where it was the last time.
const panel = by("panel");
let place = JSON.parse(localStorage.getItem("panel place") ?? "[0, 0]");
const move = ([x, y]) => {
    place = [Math.max(180 - innerWidth, Math.min(x, 60)), Math.max(-110, Math.min(y, innerHeight - 170))];
    panel.style.transform = `translate(${place[0]}px, ${place[1]}px)`;
};
move(place);
by("handle").addEventListener("pointerdown", down => {
    if (down.target.closest("button"))
        return;
    const [x, y] = place;
    const pull = event => move([x + event.clientX - down.clientX, y + event.clientY - down.clientY]);
    by("handle").setPointerCapture(down.pointerId);
    by("handle").addEventListener("pointermove", pull);
    by("handle").addEventListener("lostpointercapture", () => {
        by("handle").removeEventListener("pointermove", pull);
        localStorage.setItem("panel place", JSON.stringify(place));
    }, { once: true });
});

by("close").addEventListener("click", () => BlurCef.hide());
addEventListener("keydown", event => {
    if (event.key === "Escape")
        BlurCef.hide();
});
