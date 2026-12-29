# BlurCef

Web pages inside Blur (2010, PC): live dials and displays on the dashboard of your car, and windows over the game that you click
with the mouse. No file of the game is changed.

![Driving through Tokyo at night: speed, revs, gear and sprint time are live on the dashboard](docs/dashboard.webp)

## In the game

**The panel.** Press **F9** in a race: a window appears, and with it a pointer. Its buttons open the doors, the bonnet and the boot
of your car, its sliders set the gravity and how fast time goes, and it hands you power-ups. Drag it by its title. You can drive on
while it is open; F9 or the cross closes it. It is made with HTML, and it is there to show what one can do.

![The panel is pulled aside, and its buttons open the doors and the engine lid](docs/panel.webp)

**Live dashboards.** New cars can bring a page for their dials and displays: speed, revs, gear, sprint times, a map of the roads around
you, the song that plays with its cover, whatever its maker has thought of, as it is at this moment. The displays glow while the engine runs, the printed dials while the lights are on. In a race over
your own network, whoever sits in the car with you sees them as well.

| | |
| --- | --- |
| [BlurScriptHook](https://github.com/C6G3/BlurScriptHook) 0.11 or newer | is needed for the panel and all other windows, and 0.16 or newer for songs in a dashboard |
| [BlurTriggers](https://github.com/C6G3/BlurTriggers) | opens doors and lids, also for the panel. With it one can click on a display, or turn a knob on the dashboard |
| [BlurAddOns](https://github.com/C6G3/BlurAddOns) 0.11 or newer | is needed for new cars, and so for live dashboards |
| [BlurAdvancedCamera](https://github.com/C6G3/BlurAdvancedCamera) | puts you in the driver's seat, where one sees them best |

## Install

1. Close Blur and unpack the zip into `[game folder]`, the folder where `Blur.exe` is. If Windows asks whether to replace
   `dinput8.dll`, say yes.
2. Start the game.

That's all. These are there now:

| | |
| --- | --- |
| `[game folder]\dinput8.dll` | the ASI loader, which loads plugins into the game |
| `[game folder]\scripts\BlurCef.asi` | the plugin |
| `[game folder]\scripts\BlurCef.ini` | the one setting there is. The plugin writes this file at its first start |
| `[game folder]\scripts\BlurCef` | the browser that draws the pages, this text and the licences |
| `[game folder]\scripts\BlurScriptHook\panel.lua`, `panel` | the panel |

The download has 150 MB because there is a whole browser in it: Chromium, the one behind Google Chrome. An update is small most of the
time; its page says so.

**The first page takes up to half a minute**, because Windows looks through the new programs once. After that it takes a second.

You need version 1.2 of Blur and 64-bit Windows 10 or 11. To take the plugin out again, delete everything called `BlurCef` in
`[game folder]\scripts`.

## Windows of your own

A window is a page in HTML and a few lines of Lua. Both lie in the folder of your scripts, `[game folder]\scripts\BlurScriptHook`:

```lua
-- hello.lua: F6 opens and closes the window
local window = cef.open("hello/hello.html", { mouse = true, hidden = true })
on_key("F6", function() window:toggle() end)

function greet(name)
    return "Hello " .. name .. ", you race against " .. Amax.GetNumVehicles() - 1
end
```

```html
<!-- hello\hello.html -->
<button onclick="ask()">Hello?</button>
<script>
    const ask = async () => document.querySelector("button").textContent = await BlurCef.call("greet", "Blur");
</script>
```

So a page calls the functions of your script, and gets what they return. A script tells the page something with `window:send()`.
The numbers of your car and the map of the race reach every page by themselves. While the game runs you see each change in a page as soon as you save it.
Vue, React, three.js and the like work as well: put them beside your page as files, because pages have no internet.

Everything there is, with examples, is in the reference of BlurScriptHook:
[Web pages](https://c6g3.github.io/BlurScriptHook/#helpers). `panel.lua` and the folder `panel` are a larger example.

## Live dials in a car of your own

A new car for [BlurAddOns](https://github.com/C6G3/BlurAddOns) needs three things for them.

**In its 3D model: one picture for all dials and displays**, with nothing else on it, and with a name that no other car uses. They are drawn
with `veh_Neon_c_g_h`, the game's own material for dials and licence plates. The plugin puts the page in the place of this picture;
whoever hasn't got the plugin sees the picture itself.
[How to set that up in Blender](https://github.com/C6G3/Blender-Blur-Import-export/blob/main/BLUR_MATERIALS.md#how-dials-and-screens-work).

**In its folder: `BlurCef.ini`**, which says what shows which page.

```ini
[Screen Dashboard]
; the picture in the 3D model, by its name in there
Texture=mycar_dials
; the page, a file in the folder BlurCef next to this one
Page=dash.html
; how many pixels the page has, and how many pictures per second (60 at most)
Size=1024 1024
Rate=30
; when it glows. engine: while the engine runs. lights: while the car's lights are on. always: whatever happens
Glow=engine
```

**And the page, `BlurCef\dash.html`.** The car shows it just as it showed the picture, so each dial belongs where it was on the picture.

```html
<body style="margin: 0; background: black; color: white; font: 90px sans-serif">
    <div id="speed" style="position: absolute; left: 120px; top: 200px"></div>
    <script>
        BlurCef.on("car", car => document.getElementById("speed").textContent = Math.round(car.speed * 3.6) + " km/h");
    </script>
</body>
```

A printed dial has lamps behind it and glows with the car's lights: write `data-glow="lights"` into its element. With a line `Script=dash.lua`
the page can talk with a script in the car's folder `lua`, for buttons and for what only a script knows. That needs BlurScriptHook.

## Good to know

- **The browser is a program of its own**, `BlurCef.exe`. It starts with the first page, needs about 150 MB of memory, and ends with
  the game. When a page has nothing to show, or nobody looks at it, it does nothing.
- **Pages are locked in.** They get no internet, none of your files, no camera and no microphone: only what lies beside them. That
  also goes for the pages of cars you have downloaded. These can't call the functions of your own scripts either.
- **Keys:** the game hears them while a window is open, except while you write into a text field.
- **Pages make no sound.** A script can: `car.sound("click.wav")`, with BlurTriggers.
- **The mouse** belongs to the windows as long as one is open that wants it. Hold the right button beside them to look around with
  BlurAdvancedCamera.
- **With others in a local network,** whoever sits in your car or stands beside it sees its live dashboard, if he has BlurCef, too, and
  you see his. There is nothing to set up. Only the pictures go from PC to PC, no page and no script, and only while somebody looks:
  about 340 KB per second for a busy dashboard, 3 % of what an ordinary network cable carries. `Together=0` in `BlurCef.ini` switches it
  off. Your windows are only yours. To race with you, nobody needs the plugin.
- **Online,** nothing of yours goes to the others. In an online session scripts pause, and their windows go away as long as it lasts.

## If something is wrong

Look into `[game folder]\scripts\BlurCef.log`. The plugin writes it anew whenever the game starts. What goes wrong in a page is in
there, too, with the line.

- **There is no such file:** the plugin wasn't loaded. Take `dinput8.dll` from the zip once more, it belongs next to `Blur.exe`.
  Blur is a 32-bit game; with a 64-bit `dinput8.dll` nothing happens at all.
- **"This is not the Blur.exe the plugin was made for":** the game isn't version 1.2. The plugin stays switched off then.
- **"has no browser in it", "from another version":** unpack the whole zip once more. Security software sometimes removes a part of it.
- **F9 does nothing:** that needs BlurScriptHook 0.11 or newer. Its console (F8) says what is wrong with a script.
- **Something else?** [Write it down here](https://github.com/C6G3/BlurCEF/issues), with the log.

## What is tested

In the running game, on 26 December 2026: the panel, with every kind of thing on it (buttons, sliders, a text field, moving and closing
it), with the mouse and the keyboard, also while driving and with the camera turning, over the menus, through a loading screen into a
second race, and after a visit to the desktop; the dashboard of an add-on car with both kinds of light, in slow motion too; clicking on
one of its displays and turning its knobs; a page made with Vue; panel and dashboard in a race over the local network, alone. The panel
cost about two pictures per second out of thirty on that PC.

On 27 December 2026, with two copies of the game in a network of their own on one PC: the dashboard of one player's car on the other's
screen, as a passenger, at its wheel, and while its owner drove another car; into a second race. The sending PC spent 5 % of one
processor core on it, the other one 2 %.

On 28 December 2026: the map of a race in the display of a car, in three races one after the other, on two routes. The maps of all other
cities were only read, not driven on.

Not tried yet: the dashboards of others with two real PCs, split screen, and the AMAX online mod. If you try one of these, please
[say how it went](https://github.com/C6G3/BlurCEF/issues).

## Thanks

- [Marshall Greenblatt and the others](https://github.com/chromiumembedded/cef) behind the Chromium Embedded Framework, and everybody
  behind Chromium.
- [ThirteenAG](https://github.com/ThirteenAG/Ultimate-ASI-Loader) for Ultimate ASI Loader, the `dinput8.dll` in the zip, and
  [TsudaKageyu](https://github.com/TsudaKageyu/minhook) for MinHook.

Blur belongs to Activision. This project contains no files of the game. To build the plugin yourself, see
[docs/BUILDING.md](docs/BUILDING.md).
