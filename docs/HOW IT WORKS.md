# How it works

Two programs work together. `BlurCef.asi` is in the game: a plugin with 32 bits, like the game itself. `BlurCef.exe` runs beside it
with 64 bits: the browser (Chromium, through the Chromium Embedded Framework). The game has only 2 GB of memory, a browser needs a
lot, and when a page crashes the game goes on.

```
BlurCef.asi in the game                                    BlurCef.exe beside it
  what the car does, mouse and keys, BlurCefTell()  ---->    the page: HTML, CSS, JavaScript
  the texture in the car, the window over the game  <----    its picture, only the part that has changed
  Lua, through BlurScriptHook                       <----    BlurCef.send(), BlurCef.call()
```

What they say goes through a pipe, the pictures through shared memory (`src/Protocol.hpp`). Nobody in the game ever waits for the
browser: when it is slow, a picture is shown a little longer. When the game ends, the pipe breaks; the browser writes down what its
pages remember, and ends as well.

## A page on a screen of a car

- **The picture.** An add-on car says in its `BlurCef.ini` which texture of its 3D model shows which page. When the game has read this
  texture, the plugin puts one of its own in its place. Until the page is there, it shows what the 3D model had.
- **How often.** Never more often than the game draws itself, less from outside the car, and not at all while nobody looks at it. A page
  hears the numbers of its own car, the windows those of the car the player follows.
- **The glow.** The game's shader for things that glow (`veh_Neon`) multiplies the picture with a number that the game only sets for
  lamps. A dashboard gets what the lamp had that was drawn last, maybe one of another car. So the plugin sets this number whenever the
  game takes one of its textures (`src/Glow.cpp`).
- **Two materials.** The shader takes the fourth number of a pixel for how much it glows. `data-glow="engine"` is a display, which is
  dark glass without the engine; `data-glow="lights"` is print with lamps behind it, which burn with the car's lights. The line
  `Glow=` in the ini says it for the whole screen (`browser/Shade.hpp`).
- **The colours.** The game shows what glows about 1.55 times as bright as it is, up to white. The browser half makes up for that.

## The map of a race

The game draws the map in the corner of the screen from flat shapes, one file for each city (`Ui\Data\ipf\MiniMap\..._game.ipf`). When a race
begins, the plugin reads this file with the game's own functions (`src/game/Files.hpp`), so it also finds that of a mod. It takes the road of the
route out of it, which consists of some hundred pieces side by side (`src/Map.cpp`), and puts it where it is in the world: the game knows for each
city which part of it the map shows. Every page gets that once for each race, `BlurCef.on("map", ...)`, 10 to 70 KB. Where the car is and where it
points comes with its other numbers.

## For the others in a local network

Other players see an add-on car without having it: BlurAddOns gives them its 3D model and its sounds, but no page and no script, because
nothing that runs shall go from PC to PC. So they get the pictures of its screens (`src/Stream.hpp`), through UDP port 20106:

- Once a second a PC tells the others which screens the cars of its players have: the texture, its size, and how much it glows. With that
  the other PC puts a picture of its own in the texture's place when it loads the car.
- A PC whose player sits in such a car, or stands within 4 m of it, asks for the pictures four times per second. 1.5 seconds after the last
  question nothing comes any more.
- What goes are tiles of 16 x 16 pixels, only those that have changed, packed without losing anything (`src/Tiles.hpp`): 20 times per
  second for whoever sits in the car, 6 times for whoever stands beside it. A dashboard of 1024 x 1024 with needles and numbers that move all
  the time needs 340 KB per second like this, the first whole picture 100 KB.
- What gets lost on the way is asked for again, and each tile goes once more every six seconds in any case. When more than 5 % get lost, the
  other PC asks for fewer pictures.
- Whatever comes in is checked: it can change the pixels of this one texture, and nothing else.

Every car with a `BlurCef.ini` takes part by itself. Whoever has the car with its pages on his own PC needs no pictures: his browser draws
them, with the numbers that the game has for the other one's car. Online there is none of this.

## A window over the picture

- **Drawing.** Right before the game shows a finished picture, the plugin puts the windows on top of it, with the game's own Direct3D 9
  device. A picture always has 1080 px of the page from top to bottom, so a page looks alike on all screens, and it is drawn as finely
  as the screen is.
- **The mouse.** Windows tells the game's window where the mouse is; the plugin reads along, draws the pointer, and hands the mouse to
  the uppermost page that isn't clear in this place. Blur itself listens to "raw input": those messages are kept from it, except while
  the right button turns the camera.
- **The keys.** Blur asks DirectInput which keys are down. While a page has the keys, it finds none. A key that is still down
  afterwards stays hidden until it comes up, so the Escape that closes a window doesn't open the game's menu.
- The plugin steps into the game's window, its keyboard and its picture only when the first window is opened.

## A script and a page

`BlurCef.asi` exports a few functions, and BlurScriptHook makes Lua functions of them (`cef.open()` and so on). What a page says comes
back through `BlurCefListen`, on a thread of its own; BlurScriptHook hands it to the scripts with the next picture. All values are JSON.
`src/Plugin.cpp` has the functions, `src/Scripts.hpp` the messages.

## Safe with strangers' cars

A page comes from whoever made the car. The browser finds no other computer (`host-resolver-rules`), only knows addresses that begin with
`blurcef://`, and lets a page load nothing but the files beside it: those of the folder `BlurCef` in its add-on, or in the folder of
the player's scripts. The programs that draw the pages run in Chromium's sandbox. Pages of a car can only call functions of the scripts
that come with this car, and those get no functions that could run other code. `tests/pages/hostile.html` tries to break out.
