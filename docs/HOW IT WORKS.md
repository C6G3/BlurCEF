# How BlurCef operates

This guide is for developers. To make a page, see [Make web pages for the game](MODDING.md).

Two programs operate together:

- `BlurCef.asi` is the plugin in the game. It is a 32-bit program, because the game is a 32-bit program.
- `BlurCef.exe` is the browser. It is a 64-bit program with Chromium, through the Chromium Embedded Framework.

The game can use only 2 GB of memory, and a browser uses much memory. Thus the browser is a different program. Also, the game continues when a page crashes.

```
BlurCef.asi in the game                                     BlurCef.exe
  the data of the car, mouse and keys, BlurCefTell()  ---->    the page: HTML, CSS, JavaScript
  the texture in the car, the window on the game      <----    its picture, only the area with a change
  Lua, through BlurScriptHook                         <----    BlurCef.send(), BlurCef.call()
```

The messages go through a pipe. The pictures go through shared memory (`src/Protocol.hpp`). The game does not wait for the browser. If the browser is slow,
the game shows the last picture for a longer time. When the game stops, the pipe closes. The browser then saves the data of its pages, and stops.

## A page on a screen of a car

- **The texture.** The `BlurCef.ini` of a car contains the name of a texture in its 3D model, and the page for it. When the game loads this texture, the
  plugin replaces it with its own texture. The screen shows the texture of the 3D model until the page gives its first picture.
- **The number of pictures.** A page does not make more pictures than the game. When the player is out of the car, it makes fewer pictures. When no person
  can see the screen, it makes no pictures.
- **The data.** A page on a screen gets the data of its own car. A page in a window gets the data of the car that the camera follows.
- **The light.** The shader of the game for items with light (`veh_Neon`) multiplies the picture by a number. The game sets this number only for lamps.
  Without a correction, a dashboard gets the number of a different lamp. Thus the plugin sets this number each time the game uses a texture of the plugin
  (`src/Glow.cpp`).
- **Two materials.** The shader uses the fourth number of a pixel for its light. `data-glow="engine"` is a display. It is dark glass when the engine is
  off. `data-glow="lights"` is text with lamps behind it. These lamps are on when the lights of the car are on. The line `Glow=` in the ini file sets this
  for the full screen (`browser/Shade.hpp`).
- **The colors.** The game shows items with light approximately 1.55 times brighter than their color, up to white. The browser corrects this.

## The map of a race

The game has one file for the map of each city: `Ui\Data\ipf\MiniMap\…_game.ipf`. It contains flat shapes. When a race starts, the plugin reads this file
with the functions of the game (`src/game/Files.hpp`). Thus the plugin also finds the file of a mod.

The road of the race has some hundred pieces in this file (`src/Map.cpp`). The game knows which area of the city the map shows. From this, the plugin
calculates the position of the road in the world.

Each page gets the map one time for each race, with `BlurCef.on("map", …)`. The map has 10 KB to 70 KB. The position and the direction of the car come
with the other data of the car.

## Screens on the other PCs in a local network

The other players see an add-on car although they do not have it. BlurAddOns sends them its 3D model and its sounds. It does not send pages or scripts,
because programs must not go from PC to PC. Thus the other PCs get pictures of the screens (`src/Stream.hpp`). These pictures go through UDP port 20106:

1. One time each second, a PC tells the other PCs which screens its car has. The message contains the texture, its dimensions and its light. When the other
   PC loads the car, it puts its own picture in the position of the texture.
2. A PC asks for the pictures four times each second. It does this only while its player is in this car, or less than 4 m from it. 1.5 seconds after the
   last request, the pictures stop.
3. The pictures go as tiles of 16 x 16 pixels. Only tiles with a change go, and there is no loss of quality (`src/Tiles.hpp`). A player in the car gets
   20 pictures each second. A player near the car gets 6.
4. If a tile does not get to the other PC, this PC asks for it again. Also, each tile goes again after six seconds. If more than 5 % of the data is missing,
   the other PC asks for fewer pictures.
5. The other PC examines all data. The data can change only the pixels of this texture.

A dashboard of 1024 x 1024 pixels with needles and numbers that move continuously uses 340 KB each second. The first full picture has 100 KB.

This is automatic for all cars with a `BlurCef.ini`. If the other player also has the add-on, there are no pictures from the network. The browser on that PC
then makes the picture, with the data of the car from the game. Online, this function is off.

## A window on the picture

- **The picture.** Immediately before the game shows a finished picture, the plugin puts the windows on it. It uses the Direct3D 9 device of the game. The
  height of a page is always 1080 pixels, thus a page looks the same on all screens. The browser makes it in the resolution of the screen.
- **The mouse.** Windows tells the window of the game where the mouse is, and the plugin reads these messages. The plugin shows the pointer, and gives the
  mouse to the top page that is not transparent at this position. The game uses "raw input". The plugin does not let the game get these messages, but it
  lets them through while the right mouse button turns the camera.
- **The keys.** The game asks DirectInput which keys are down. While a page has the keys, the game gets none. If a key is down when the window closes, the
  game does not get this key until you release it. Thus the Esc key that closes a window does not open the menu of the game.

The plugin connects to the window, the keyboard and the picture of the game only when the first window opens.

## A script and a page

`BlurCef.asi` exports some functions. BlurScriptHook makes Lua functions from them, for example `cef.open()`. The messages of a page come through
`BlurCefListen`, on a different thread. BlurScriptHook gives them to the scripts with the subsequent picture. All values are JSON. `src/Plugin.cpp` contains
the functions, and `src/Scripts.hpp` contains the messages.

## Protection from unknown pages

A page comes from the person who made the car. Thus there are these limits:

| Subject | Limit |
| --- | --- |
| Network | The browser cannot find other computers (`host-resolver-rules`). It knows only addresses that start with `blurcef://`. |
| Files | A page can load only files from the folder `BlurCef` of an add-on, or from the folder of the scripts of the player. |
| Programs | The programs that make the pictures of the pages operate in the sandbox of Chromium. |
| Lua | A page of a car can call only the functions of the scripts in the same add-on. These scripts do not get functions that can start other code. |

`tests/pages/hostile.html` is a page that tries to go around these limits.
