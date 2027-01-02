# BlurCef

BlurCef is a plugin for Blur (2010, PC). It shows web pages in the game: on the dashboard of your car, and in windows above the game that you click with
the mouse. It does not change the files of the game.

![The dashboard of a car: the speed, the gear and the song change while the car drives](docs/dashboard.webp)

These words have a special meaning in the guides:

| Word | Meaning |
| --- | --- |
| **page** | An HTML file with its styles, scripts and pictures. |
| **display** | A part of a car, for example a screen in the dashboard, that shows a page. |
| **add-on** | A folder, or one `.pak` file, with new items for the game, for example a new car. See [BlurAddOns](https://github.com/C6G3/BlurAddOns). |
| `[game folder]` | The folder that contains `Blur.exe`. |

## What the plugin does

**Displays in cars.** An add-on car can have a page on its dashboard. The page shows the speed, the engine speed, the gear, a map or the song, at the
correct time.

**Lamps.** A page can also be on the lamps of an add-on car. For example, the indicators become bright one after the other, or a lamp goes from red to blue with the siren.

**Windows.** A Lua script can open a page above the game. Its buttons call functions of the script.

**The test window.** Press **F9** during a race. A window with liquid opens, and its buttons float in it. Move the window, and the liquid moves also. If
you shake the window, the buttons fall out. This window is only a rough test. It shows what is possible.

![The test window: the liquid moves with the window, and the buttons fall out](docs/test_html_menu.webp)

| Button | Function |
| --- | --- |
| Slow motion | Sets the speed of the game to 0.35. |
| Moon | Sets the gravity of the moon. |
| Nitro | Gives you a nitro. |
| Doors | Opens the two doors. |
| Next song | Plays a different song. The music of the game must be on. |
| ↺ | Puts all buttons back into the window. |
| ✕ | Closes the window. F9 does the same. |

## Which plugins are necessary

| You want | Necessary |
| --- | --- |
| the test window, and all other windows | [BlurScriptHook](https://github.com/C6G3/BlurScriptHook) 0.19 or newer |
| a dashboard with pages, or lamps with pages | [BlurAddOns](https://github.com/C6G3/BlurAddOns) 0.18 or newer, and an add-on car |
| buttons and knobs on the dashboard | [BlurTriggers](https://github.com/C6G3/BlurTriggers) 0.7 or newer |
| to see the dashboard from the seat of the driver | [BlurAdvancedCamera](https://github.com/C6G3/BlurAdvancedCamera) |

> [!NOTE]
> The download of [BlurScriptHook](https://github.com/C6G3/BlurScriptHook) contains all five plugins. This is the easiest procedure.

## Install the plugin

Version 1.2 of Blur and a 64-bit Windows 10 or 11 are necessary.

1. Download the newest `BlurCef-….zip` from the [Releases](https://github.com/C6G3/BlurCEF/releases) page.
2. Close Blur.
3. Unzip the file into `[game folder]`.
4. If Windows shows a message about `winmm.dll`, replace this file.
5. Start Blur.

To install a newer version, do the same steps with the full new zip file.
Versions before 0.4 used the name `dinput8.dll` for `winmm.dll`. If no other mod uses `dinput8.dll`, delete this file.

| File | Function |
| --- | --- |
| `[game folder]\winmm.dll` | Loads plugins into the game. This is the 32-bit version of Ultimate ASI Loader. |
| `[game folder]\scripts\BlurCef.asi` | The plugin. |
| `[game folder]\scripts\BlurCef.json` | Your settings. The plugin makes this file at its first start. |
| `[game folder]\scripts\BlurCef` | The browser that shows the pages. |
| `[game folder]\scripts\BlurScriptHook\test_html_menu.lua` and the folder `test_html_menu` | The test window. |

The download has 150 MB because it contains a full browser: Chromium. Google Chrome uses the same browser.

The first page shows after a maximum of 30 seconds, because Windows examines the browser one time. The subsequent pages show after one second.

To remove the plugin, delete all files and folders in `[game folder]\scripts` that start with `BlurCef`.

## Settings

Open `[game folder]\scripts\BlurCef.json` with a text editor. A change operates from the next lobby on.

| Group | Name | Function | Usual value |
| --- | --- | --- | --- |
| `lan` | `together` | `true`: other players in your local network see your dashboard, and you see theirs. All players must have BlurCef. | `true` |

An add-on car has a `BlurCef.json` of its own. It contains the displays of the car. See [All names in BlurCef.json](docs/MODDING.md#all-names-in-blurcefjson).

## Make your own pages

| You want to | See |
| --- | --- |
| make a window with buttons | [Example 1](docs/MODDING.md#example-1-a-window-with-a-button) |
| show data of the race | [Example 2](docs/MODDING.md#example-2-send-data-to-the-page) |
| make a display in your car | [Example 3](docs/MODDING.md#example-3-a-display-that-shows-the-speed) |
| add buttons to a display | [Example 4](docs/MODDING.md#example-4-a-display-with-buttons) |
| show a warning light | [Example 5](docs/MODDING.md#example-5-a-warning-light) |
| put a page on a lamp of your car | [Example 6](docs/MODDING.md#example-6-a-lamp-that-shows-a-page) and [Example 7](docs/MODDING.md#example-7-a-lamp-that-is-red-and-blue) |
| know all values that a page gets | [What a page can get](docs/MODDING.md#what-a-page-can-get) |
| find a function | [List of all functions](https://c6g3.github.io/BlurScriptHook/#helpers), groups "Web pages" and "In a web page" |
| know how the plugin works | [How it works](docs/HOW%20IT%20WORKS.md) |

## Safety and performance

| Subject | Data |
| --- | --- |
| **Internet** | Pages have no internet connection. They read only the files next to them. |
| **Pages of add-ons** | They cannot call the functions of your own scripts. |
| **Memory** | The browser uses 150 MB. It starts with the first page, and it stops with the game. A page that you do not see does no work. |
| **Speed of the game** | The test window makes the game slower by 4 pictures each second, from 33 to 29. This was measured on one PC. |
| **Keys** | The game gets all keys, but not while you write into a text field. |

## With other players

| Where you play | What occurs |
| --- | --- |
| local network | A player near your car sees your dashboard, if this player has BlurCef also. Your PC sends only pictures, with a maximum of 340 KB each second. To stop this, set `together` to `false` in the [settings](#settings). |
| online | Not possible while plugins are active. See [Online play](#online-play). |

## Online play

You cannot play online while plugins are active. If you select **online** in the multiplayer menu, Blur shows this message:

![The message "ASI loader detected" in the menu of Blur](docs/online.jpg)

To play online:

1. Close Blur.
2. In `[game folder]`, change the name `winmm.dll` to `winmm.dll.bak`. All plugins are then off.
3. Start Blur.

To use the plugins again, close Blur, and remove `.bak` from the name. Single player, split-screen and the local network are always possible.

## If something is incorrect

First, open `[game folder]\scripts\BlurCef.log`. The plugin writes this file again each time the game starts. It also contains errors in pages.

| What you see | Cause | What you do |
| --- | --- | --- |
| There is no log file. | The game did not load the plugin. | Put `winmm.dll` from the zip file next to `Blur.exe` again. Blur is a 32-bit program. A 64-bit `winmm.dll` does not work. |
| "This is not the Blur.exe the plugin was made for" | Your game does not have version 1.2. | Install version 1.2 of Blur. |
| "has no browser in it", "from another version" | A part of the plugin is missing. | Unzip the full zip file again. Some antivirus programs delete a file. |
| F9 does nothing. | BlurScriptHook is missing, or a script has an error. | Press F8, and look at the page **Scripts**. |
| "There is no song now" | The music of the game is off. | Set the music to on in the options of the game. |

If this does not help you, [write to us](https://github.com/C6G3/BlurCEF/issues), and add the log file.

## Tests

These functions were tested in the game in December 2026 and January 2027:

- all buttons of the test window
- windows during a race, above menus, and in a second race
- the dashboard of an add-on car, with buttons and knobs
- a page on the lamps of an add-on car: daytime lights, indicators and siren
- the dashboard of a different player in a local network, with two copies of the game on one PC
- a page with Vue

These items were not tested: the dashboards of other players with two PCs, and two players on one screen.

## Thanks

- [Marshall Greenblatt](https://github.com/chromiumembedded/cef) and others made the Chromium Embedded Framework.
- [ThirteenAG](https://github.com/ThirteenAG/Ultimate-ASI-Loader) made Ultimate ASI Loader, the `winmm.dll` in the zip file.
- [TsudaKageyu](https://github.com/TsudaKageyu/minhook) made MinHook.

Blur is the property of Activision. This project contains no files of the game. To build the plugin, see [docs/BUILDING.md](docs/BUILDING.md).
