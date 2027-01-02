# Build BlurCef

This guide is for developers. A player does not build the plugin: the [Releases](https://github.com/C6G3/BlurCEF/releases) contain all files.

`[game folder]` is the folder that contains `Blur.exe`.

## Build and install

These items are necessary:

- Visual Studio 2022 with **Desktop development with C++**
- an internet connection for the first build. The build downloads the Chromium Embedded Framework (130 MB).

1. Open PowerShell in the folder of the project.
2. Build the plugin and the browser:

   ```powershell
   .\build.ps1 -Test
   ```

   The plugin, the browser and the ASI loader are then in the folder `dist`. With `-Test`, programs also examine all functions that operate without the
   game.
3. Close the game.
4. Put the files into the game:

   ```powershell
   .\install.ps1 -Game "[game folder]"
   ```

To remove the plugin, close the game, and use this command:

```powershell
.\install.ps1 -Game "[game folder]" -Remove
```

The game is a 32-bit program, thus the plugin must be 32-bit. The browser is 64-bit. Thus this project contains two builds.

[How BlurCef operates](HOW%20IT%20WORKS.md) tells you how the two programs operate together.

## The folders of the project

| Folder or file | Contents |
| --- | --- |
| `src` | the plugin in the game |
| `src/Browser`, `src/Pipe`, `src/SharedBoard`, `src/Protocol` | the connection with the browser. The last three are in the two programs. |
| `src/CarScreens`, `src/Screen`, `src/Glow`, `src/CarData` | the pages on the screens of cars, and the data of the car for the pages |
| `src/Electrics`, `src/BlurElectrics.hpp` | the values that pages use together with scripts and other plugins. The values are in BlurAddOns. |
| `src/Map`, `src/RaceMap` | the roads of a race, from the file for the map of the game |
| `src/Stream`, `src/Tiles` | the pictures of the screens for the other PCs in a local network |
| `src/Settings`, `src/AddOn` | the `BlurCef.json` of the player and of a car, and the files of an add-on |
| `src/SettingsTree.hpp` | reads `.json` files, and tells the user which line has an error. This file is the same in all five plugins. If you change it, copy it into the others. |
| `src/BlurCef.json` | the settings of the player. The build puts them into the plugin. |
| `src/PageFiles`, `src/BlurFiles.hpp` | the files that a page can load |
| `src/Windows`, `src/GameWindow`, `src/Pointer`, `src/Direct3d` | the windows on the picture, with the mouse and the keys |
| `src/Scripts`, `src/Plugin` | the functions for BlurScriptHook, and the start of the plugin |
| `src/OnlineLock.hpp` | the message that prevents online play |
| `src/game` | the addresses in `Blur.exe`, and the structure of cars, cameras and textures in memory |
| `browser` | the browser |
| `scripts` | the window `test_html_menu` for the folder `scripts` of the game |
| `tests` | the test programs |
| `tools` | `get_cef.ps1` gets the Chromium Embedded Framework. `get_loader.ps1` gets the ASI loader. `make_game_bytes.py` writes down the first bytes of each function that the plugin uses. |
| `third_party` | [MinHook](https://github.com/TsudaKageyu/minhook), and the license of the ASI loader |

These are the files of the browser:

| File in `browser` | Function |
| --- | --- |
| `Page` | One page. |
| `Shade` | Calculates the picture that a car shows from the picture of the page. |
| `App` | Gives each page the objects `BlurCef` and `electrics`. |
| `Files` | Gives a page its files. |

## The test programs

| Program | What it examines |
| --- | --- |
| `browser_test` | a page on a screen, and a page that tries to do things that are not permitted |
| `windows_test` | a window with mouse and keys |
| `files_test` | the files that a page can load |
| `stream_test` | the pictures between two PCs, also when some of the data does not get to the other PC. With your own page, it measures the quantity of data. |
| `map_test` | the map of a race. With a folder of files, it examines the maps of the game. |
| `page_picture` | nothing. It shows a page on a picture of the game. |

## Use a newer version of the framework

1. Find the version for `windows64` on [cef-builds.spotifycdn.com](https://cef-builds.spotifycdn.com/index.html). Use the file with `minimal` in its name.
2. Write its name and its checksum into `tools/get_cef.ps1`.
3. Add 1 to `kProtocol` in `src/Protocol.hpp`. The plugin then finds a browser from a different version, and tells the player.
4. Build the plugin, and do the tests.

`browser/App.cpp` contains the settings with which the browser starts.

## Make a release

1. Write the new version into `CMakeLists.txt`.
2. Write the changes into `docs/releases/v<version>.md`. GitHub shows this text on the page of the release.
3. Commit the files, and push them to `main`.
4. Push a tag with the name of the version, for example `v0.5.0`.

`.github/workflows/release.yml` then makes one `.zip` file with all files, and the release.

## The ASI loader

The ASI loader is not in this repository. `tools/get_loader.ps1` gets the 32-bit version from an official release of
[Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader), and compares its checksum. Then it changes the name from `dinput8.dll` to
`winmm.dll`. Other mods for Blur use the name `dinput8.dll`, and AMAX uses the name `d3d9.dll`.
