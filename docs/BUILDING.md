# Building BlurCef

You need Visual Studio 2022 with "Desktop development with C++". In PowerShell, in the folder of the project:

```
.\build.ps1                                 builds the plugin and the browser, and gets the ASI loader, all into the folder dist
.\build.ps1 -Test                           also tries everything that works without the game
.\install.ps1 -Game "[game folder]"         puts them into the game (close it first)
.\install.ps1 -Game "[game folder]" -Remove takes them out again
```

The first time, this downloads 130 MB: the Chromium Embedded Framework. The plugin has to be 32-bit, like the game, and the browser
64-bit, so there are two builds in one.

GitHub builds every push in the same way. A tag such as `v0.1.0` makes a release out of it, with the text from `docs/releases`, a
zip with everything, and a small one for those who have the browser already.

How it works is in [HOW IT WORKS.md](HOW%20IT%20WORKS.md).

## What is where

| | |
| --- | --- |
| `src` | the plugin in the game |
| `src/Browser`, `src/Pipe`, `src/SharedBoard`, `src/Protocol` | the connection with the browser. The last three are in both programs |
| `src/CarScreens`, `src/Screen`, `src/Glow`, `src/CarData` | the pages on the screens of cars, and the numbers all pages get about the car |
| `src/Map`, `src/RaceMap` | the roads of a race, out of the file for the game's own map |
| `src/Stream`, `src/Tiles` | the pictures of these screens for the others in a local network |
| `src/Settings`, `src/AddOn` | the car's `BlurCef.ini`, that of the player, and the files a car brings along |
| `src/Windows`, `src/GameWindow`, `src/Pointer`, `src/Direct3d` | the windows over the picture: where they are, mouse and keys, and drawing them |
| `src/Scripts`, `src/Plugin` | what BlurScriptHook hears and calls, and the start |
| `src/game` | the places in `Blur.exe` the plugin uses, and what cars, cameras and textures look like in memory |
| `browser` | the browser: `Page` is one page, `Shade` makes out of it what a car shows, `App` has the object `BlurCef` of every page, `Files` lets it get its files |
| `scripts` | the panel, which goes into the game's `scripts` folder besides the plugin |
| `tests` | `browser_test` tries a page on a screen and one that wants what it mustn't have, `windows_test` a window with mouse and keys, `stream_test` the way of a screen from one PC to another, also when much gets lost; with a page of yours it measures how much that takes. `map_test` reads the map of a race, and with a folder of them those of the game. `page_picture` shows any page over a picture of the game |
| `tools` | `get_cef.ps1` and `get_loader.ps1` get what belongs to others; `make_game_bytes.py` notes the first bytes of every function used |
| `third_party` | [MinHook](https://github.com/TsudaKageyu/minhook), and the licence of the ASI loader |

## Another version of the framework

The name and the checksum of the download stand in `tools/get_cef.ps1`. Take the "minimal" one for windows64 from
[cef-builds.spotifycdn.com](https://cef-builds.spotifycdn.com/index.html). `browser/App.cpp` has the switches it runs with. After
that, everybody needs the large zip once more: `kProtocol` in `src/Protocol.hpp` goes up, so that nobody mixes the two.
