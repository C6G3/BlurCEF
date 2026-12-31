# Make web pages for the game

A page is an HTML file. BlurCef can show it in two places: in a window above the game, or on a display in a car. This guide shows how to make each of
them, with full examples. Each example has a table that describes its parts.

- [Before you start](#before-you-start)
- [Example 1: A window with a button](#example-1-a-window-with-a-button)
- [Example 2: Send data to the page](#example-2-send-data-to-the-page)
- [Example 3: A display that shows the speed](#example-3-a-display-that-shows-the-speed)
- [Example 4: A display with buttons](#example-4-a-display-with-buttons)
- [Example 5: A warning light](#example-5-a-warning-light)
- [Example 6: A lamp that shows a page](#example-6-a-lamp-that-shows-a-page)
- [What a page can get](#what-a-page-can-get)
- [All options of a window](#all-options-of-a-window)
- [All lines of BlurCef.ini](#all-lines-of-blurcefini)
- [What a page cannot do](#what-a-page-cannot-do)
- [If a page does not work](#if-a-page-does-not-work)

## Before you start

| You want to make | Necessary |
| --- | --- |
| a window | BlurCef and [BlurScriptHook](https://github.com/C6G3/BlurScriptHook) |
| a display in your own car | BlurCef, [BlurAddOns](https://github.com/C6G3/BlurAddOns) and an add-on: [Make an add-on car](https://github.com/C6G3/BlurAddOns/blob/main/docs/MAKE-A-CAR.md) |

You must know a small quantity of HTML and JavaScript. The examples are complete, thus you can copy them and change them.

The page has a height of 1080 pixels on all screens. Thus it looks the same on all PCs.

You can change a page while the game runs. Save the file, and the page starts again.

## Example 1: A window with a button

This window has one button. A click sets the game to slow motion. It uses two files.

`[game folder]\scripts\BlurScriptHook\slow.lua`:

```lua
local window = cef.open("slow/slow.html", { mouse = true, hidden = true })

on_key("F6", function()
    window:toggle()
end)

function slow(factor)
    return game_speed(factor)
end
```

`[game folder]\scripts\BlurScriptHook\slow\slow.html`:

```html
<body style="margin: 0; color: white; font: 30px sans-serif">
    <div style="position: absolute; left: 60px; top: 300px; padding: 20px; background: #111c">
        <button id="slow">Slow motion</button>
        <span id="now"></span>
    </div>
    <script>
        document.getElementById("slow").onclick = async () => {
            const speed = await BlurCef.call("slow", 0.3);
            document.getElementById("now").textContent = speed;
        };
    </script>
</body>
```

The script:

| Item | Function |
| --- | --- |
| [`cef.open(page, options)`](https://c6g3.github.io/BlurScriptHook/#cef.open) | Opens a page in a window, and gives you this window. The page is in the folder of the script. |
| `mouse = true` | The player gets a pointer while the window shows. Without this option, the player can see the page but cannot click it. |
| `hidden = true` | The window does not show immediately. It shows when the script tells it to. |
| [`on_key("F6", function)`](https://c6g3.github.io/BlurScriptHook/#on_key) | Runs the function each time you press F6. |
| `window:toggle()` | Shows the window, or hides it. `window:show()` and `window:hide()` do only one of these. |
| `function slow(factor)` | A usual function. The page can call it, because it is not `local`. |
| [`game_speed(factor)`](https://c6g3.github.io/BlurScriptHook/#game_speed) | Sets the speed of the game: `1` is usual, and `0.3` is slow. It gives you the new speed. |

The page:

| Item | Function |
| --- | --- |
| `BlurCef` | This object is available in all pages. You do not add a file for it. |
| [`BlurCef.call("slow", 0.3)`](https://c6g3.github.io/BlurScriptHook/#BlurCef.call) | Calls the function `slow` of the script with the value `0.3`. |
| `await` | Waits for the result of the function. This is JavaScript. Use it only in a function with `async`. |

**Why is there no line that connects the page to the script?** Because the script opened the page. A page can call all functions of the script that opened
it. `BlurCef.call("doors.open")` calls the function `open` in your script `doors.lua`.

Where the page has no background, you see the game.

## Example 2: Send data to the page

This window shows your position in the race.

`place.lua`:

```lua
local window = cef.open("place/place.html")

start(function()
    while true do
        window:show(in_race())
        local _, place = Amax.SP_StreetRaceState()
        window:send("place", { place = place or 0, cars = Amax.GetNumVehicles() })
        wait(500)
    end
end)
```

`place\place.html`:

```html
<body style="margin: 0; color: white; font: 60px sans-serif">
    <div id="text" style="position: absolute; right: 60px; top: 60px"></div>
    <script>
        BlurCef.on("place", now => {
            document.getElementById("text").textContent = now.place + " / " + now.cars;
        });
    </script>
</body>
```

| Item | Function |
| --- | --- |
| [`start(function)`](https://c6g3.github.io/BlurScriptHook/#start) | Runs a function while the script continues. Here it runs again and again. |
| [`in_race()`](https://c6g3.github.io/BlurScriptHook/#in_race) | `true` during a race. `window:show(false)` hides the window. |
| [`Amax.SP_StreetRaceState()`](https://c6g3.github.io/BlurScriptHook/#Amax.SP_StreetRaceState), [`Amax.GetNumVehicles()`](https://c6g3.github.io/BlurScriptHook/#Amax.GetNumVehicles) | Functions of the game (natives). The second value of the first function is your position. |
| [`window:send(name, value)`](https://c6g3.github.io/BlurScriptHook/#window) | Sends a value to the page. It can be a number, a text, `true`, `false` or a table. |
| [`wait(500)`](https://c6g3.github.io/BlurScriptHook/#wait) | Waits for 500 milliseconds. The game continues during this time. |
| [`BlurCef.on(name, function)`](https://c6g3.github.io/BlurScriptHook/#BlurCef.on) | Runs a function each time a value with this name comes. |

The opposite direction is also possible: `BlurCef.send("name", value)` in the page, and `window:on("name", function)` in the script.

**Which one do you use?** Use `BlurCef.call()` when a click must start a function. Use `send()` and `on()` for values that change frequently.

## Example 3: A display that shows the speed

This example puts a page on a display in the cabin of your car. No script is necessary.

**1. In the 3D model**, give the display a texture of its own, for example `my_car_display`. No other part of the car, and no other car, can use this
texture. Use the material `veh_Neon_c_g_h`. See
[How dials and screens work](https://github.com/C6G3/Blender-Blur-Import-export/blob/main/BLUR_MATERIALS.md#how-dials-and-screens-work).

**2. In your add-on**, write this `BlurCef.ini`:

```ini
[Screen Dashboard]
Texture=my_car_display
Page=dash.html
Size=1024 1024
Rate=30
Glow=engine
```

**3. In the folder `BlurCef` of your add-on**, make `dash.html`:

```html
<body style="margin: 0; background: black; color: white; font: 200px sans-serif">
    <div id="speed" style="position: absolute; left: 120px; top: 300px"></div>
    <script>
        BlurCef.on("car", car => {
            document.getElementById("speed").textContent = Math.round(car.speed * 3.6);
        });
    </script>
</body>
```

| Item | Function |
| --- | --- |
| `[Screen Dashboard]` | Makes a display with the name `Dashboard`. |
| `Texture=` | The texture in the 3D model. The plugin replaces it with the page. |
| `Page=` | The page. It is in the folder `BlurCef` of the same add-on. |
| `Size=` | The width and the height of the page in pixels. Use the same proportions as the texture. |
| `Rate=` | The number of pictures each second. The maximum is 60. A larger number makes the game slower. |
| `Glow=engine` | The display is on while the engine runs. |
| `BlurCef.on("car", function)` | Runs the function for each new value of the car. The plugin sends these values. You do not send them. |
| `car.speed` | The speed in meters each second. Multiply it by 3.6 for km/h, or by 2.237 for mph. |

A player who does not have BlurCef sees your texture on the display. Thus give it a good picture.

One texture can contain more than one display. Put each display at its position on the page.

## Example 4: A display with buttons

A trigger on the car can change the page. It uses the plugin [BlurTriggers](https://github.com/C6G3/BlurTriggers) and a script. Add this line to
`BlurCef.ini`:

```ini
Script=dash.lua
```

`BlurTriggers.ini` in your add-on:

```ini
[Trigger Next view]
Point=-0.28 0.43 0.55
View=inside
Reach=0.02
Text=Next view
Script=dash.lua
Function=next_view
```

`lua\dash.lua` in your add-on:

```lua
local display = cef.screen("Dashboard")
local view = 0

function next_view()
    view = (view + 1) % 3
    display:send("view", view)
    car.sound("click.wav", "SteeringWheel", 0.4)
end
```

In `dash.html`:

```js
BlurCef.on("view", number => {
    document.body.dataset.view = number;
});
```

| Item | Function |
| --- | --- |
| `[Trigger Next view]` | A point in the cabin that you can click. The [guide for triggers](https://github.com/C6G3/BlurTriggers/blob/main/docs/MODDING.md) describes all its lines. |
| [`cef.screen("Dashboard")`](https://c6g3.github.io/BlurScriptHook/#cef.screen) | Gives you the display with this name. The name is from `[Screen Dashboard]`. |
| `display:send("view", view)` | The same function as for a window. |
| `Script=dash.lua` in `BlurCef.ini` | Lets the page call the functions of this script with `BlurCef.call()`. Without this line, only the script can send data. |
| `document.body.dataset.view` | Usual JavaScript. Your CSS can use it to show the correct view. |

## Example 5: A warning light

`electrics` is available in all pages. It is one table for pages, scripts and plugins, with the values of the car. The plugin
[BlurAddOns](https://github.com/C6G3/BlurAddOns) 0.17 is necessary.

```html
<body style="margin: 0; background: black; font: 120px sans-serif">
    <div id="abs" style="color: orange; visibility: hidden">ABS</div>
    <button id="hazard">Hazard lights</button>
    <script>
        electrics.on("abs_active", isActive => {
            document.getElementById("abs").style.visibility = isActive ? "visible" : "hidden";
        });
        document.getElementById("hazard").onclick = () => electrics.toggle("hazard");
    </script>
</body>
```

| Item | Function |
| --- | --- |
| [`electrics.on(name, function)`](https://c6g3.github.io/BlurScriptHook/#electrics.on) | Runs the function each time this value changes, and one time at the start. |
| `abs_active` | `true` while you brake and a wheel turns too slowly. |
| `isActive ? "visible" : "hidden"` | Usual JavaScript: the first text when the value is `true`, and the second text when it is `false`. |
| `electrics.toggle("hazard")` | Sets the hazard lights to on or off. |

`electrics.values.kmh` reads a value immediately, and `electrics.values.boost = 0.8` writes one. The guide
[Shared values](https://github.com/C6G3/BlurAddOns/blob/main/docs/SHARED-VALUES.md) shows all values.

**When do you use `BlurCef.on("car")`?** For needles and for all values that change in each picture. Use `electrics` for switches, warning lights, and
values from scripts.

## Example 6: A lamp that shows a page

A page can also be on a lamp on the outside of the car. In this example, four lamps become bright one after the other when the car indicates to the left.

**In the 3D model**, give the lamps a new texture, for example `my_car_lamps`, and the material `veh_Neon_c_g_h`. The texture has four areas with the same
width, one for each lamp. The names of the parts are as for all indicators, for example `e_SignalLight_FrontLeft`.

`BlurCef.ini`:

```ini
[Screen Lamps]
Texture=my_car_lamps
Page=lamps.html
Size=256 64
Rate=60
Glow=always
Place=outside
```

`BlurCef\lamps.html`:

```html
<body style="margin: 0; background: black">
    <script>
        const lamps = [0, 1, 2, 3].map(number => {
            const lamp = document.createElement("div");
            lamp.style.cssText = `position: absolute; left: ${number * 64}px; width: 64px; height: 64px; background: orange; opacity: 0`;
            document.body.append(lamp);
            return lamp;
        });
        electrics.on("signal_left_lamp", isLit => {
            lamps.forEach((lamp, number) => {
                lamp.style.transition = isLit ? `opacity 50ms ${number * 55}ms` : "opacity 90ms";
                lamp.style.opacity = isLit ? 1 : 0;
            });
        });
    </script>
</body>
```

| Item | Function |
| --- | --- |
| `Place=outside` | The page is on the outside of the car. Only your own car shows it. All other cars of the same type show the texture of the 3D model. The page also keeps its full speed when you look at the car from the outside. |
| `Glow=always` | The page is also bright when the engine is off. |
| `signal_left_lamp` | A value of BlurAddOns. It is `true` each time the lamps of the left indicator are bright. |
| `transition: opacity 50ms 55ms` | Usual CSS: the change starts after 55 milliseconds, and it continues for 50 milliseconds. Each lamp starts later than the one before it. |
| `background: black` | A black area of the page is a lamp that is off. |

A player who does not have BlurCef sees the texture. BlurAddOns then makes all lamps bright at the same time.

## What a page can get

The plugin sends these values to all pages. No script is necessary.

`BlurCef.on("car", car => …)`, for each picture of the game:

| Value | Meaning |
| --- | --- |
| `car.speed` | speed in meters each second |
| `car.revs`, `car.revLimit` | engine speed, and its maximum, in revolutions each minute |
| `car.gear` | gear. `-1` is reverse. |
| `car.throttle`, `car.brake` | 0 to 1 |
| `car.steering` | -1 (left) to 1 (right) |
| `car.g` | the forces on the car: `[right, up, forward]` |
| `car.engine`, `car.lights`, `car.highBeam`, `car.handbrake`, `car.onGround` | `true` or `false` |
| `car.place` | the position in the world, in meters: `[x, y, z]`. `y` is the height. |
| `car.heading` | the direction in degrees: 0 is up on the map, and 90 is right |
| `car.car` | the number of the car |

The function gets a second value: the seconds since the last picture, in the time of the game.

`BlurCef.on("map", map => …)`, one time for each race:

| Value | Meaning |
| --- | --- |
| `map.roads` | the areas of the road. Each area is a list of its corners: `[x, z, x, z, …]`. |
| `map.start` | the start line |
| `map.name` | the name of the route |

Songs, positions of other cars and all other data come from a script. See
[`music.track()`](https://c6g3.github.io/BlurScriptHook/#music.track) and the [list of all functions](https://c6g3.github.io/BlurScriptHook/).

To close its own window, a page calls [`BlurCef.hide()`](https://c6g3.github.io/BlurScriptHook/#BlurCef.hide).

## All options of a window

`cef.open("page.html", { … })`:

| Option | Function | If it is not there |
| --- | --- | --- |
| `mouse = true` | The player gets a pointer. | The player cannot click. |
| `keys = true` | The page gets all keys, and the game gets none. Escape closes the window. | The game gets the keys. The page gets them only while the player writes into a text field. |
| `hidden = true` | The window does not show until you call `window:show()`. | It shows immediately. |
| `x`, `y`, `width`, `height` | A part of the screen, in pixels of the page. | The full screen. |

`window:close()` closes the window permanently. `window:is_shown()` tells you if it shows. `window:on_show(function)` runs a function each time the window
shows or hides.

## All lines of BlurCef.ini

`BlurCef.ini` in an add-on. Each display has its own `[Screen …]`.

| Line | Function | Permitted values | If the line is not there |
| --- | --- | --- | --- |
| `Texture=` | The texture in the 3D model. | a name | The display does not work. |
| `Page=` | The page. | a `.html` file | The display does not work. |
| `Size=` | The width and the height in pixels. | 16 to 4096 | `1024 1024` |
| `Rate=` | Pictures each second. | 1 to 60 | `30` |
| `Glow=` | When the display is on. | `engine`, `lights`, `always` | `engine` |
| `Brightness=` | How bright the display is. | 0 to 10 | `1` |
| `Script=` | A script that the page can call. | a `.lua` file | The page cannot call a script. |
| `Place=` | `outside`: for lamps on the outside of the car. See [Example 6](#example-6-a-lamp-that-shows-a-page). | `inside`, `outside` | `inside` |

A part of a page can be on with the lights of the car, not with the engine. Add `data-glow="lights"` to its HTML element. Use this for printed dials.

## What a page cannot do

| | |
| --- | --- |
| Internet | A page has no internet connection. Put all libraries, fonts and pictures next to the page. Vue, React and three.js then work correctly. |
| Files of the PC | A page can read only the files next to it. |
| Sound | A page makes no sound. Use [`car.sound()`](https://c6g3.github.io/BlurScriptHook/#car.sound) in a script. |
| Camera and microphone | They are not available. |
| Your own scripts | A page of an add-on can call only the script of this add-on. |

## If a page does not work

Open `[game folder]\scripts\BlurCef.log`. It contains the errors of the plugin and of the pages, with the line number.

| What you see | Cause | What you do |
| --- | --- | --- |
| The window does not show. | The script has an error. | Press F8 in the game, and look at the page **Scripts**. |
| The window is empty. | The page has an error, or its name is incorrect. | Open the page in a usual browser. Errors that are not about `BlurCef` show there also. |
| A click does nothing. | `mouse = true` is missing, or the function in the script is `local`. | Correct the script. |
| The display shows your texture, not the page. | `Texture=` has a different name than the texture in the 3D model. | Open the model in [26Viewer](https://github.com/C6G3/26Viewer), and click **Textures…**. |
| The same, and the name is correct. | The texture belongs to a car of the game. The plugin does not find such textures. | Give the display a new texture with a new name. |
| The first page shows after 30 seconds. | Windows examines the browser one time. | Wait. The subsequent pages show after one second. |

## Related guides

| Guide | Subject |
| --- | --- |
| [How it works](HOW%20IT%20WORKS.md) | The structure of the plugin, for programmers. |
| [Write scripts](https://github.com/C6G3/BlurScriptHook/blob/main/docs/MODDING.md) | Lua for beginners in Blur. |
| [Make triggers](https://github.com/C6G3/BlurTriggers/blob/main/docs/MODDING.md) | Points on the car that you can click. |
| [Shared files](https://github.com/C6G3/BlurAddOns/blob/main/docs/SHARED-FILES.md) | Use pages of a different add-on. |
| [Shared values](https://github.com/C6G3/BlurAddOns/blob/main/docs/SHARED-VALUES.md) | `electrics.values`: one table for pages, scripts and plugins. |
| `test_html_menu.lua` and the folder `test_html_menu` in `[game folder]\scripts\BlurScriptHook` | A larger example: a window with liquid and buttons. |
