#pragma once
// Every place in Blur.exe that the plugin touches. Blur.exe is always loaded at 0x00400000, so these addresses never move.
// They belong to one build of the game: GameCheck.cpp compares the code at each of them before the plugin changes anything.

#include <cstdint>

namespace blur::address {

/// Reads a texture out of a 3D model (stream, texture; cdecl). Afterwards the texture has its name and its picture.
inline constexpr std::uintptr_t kReadTexture = 0x006E1510;

/// The cameras, once per picture: afterwards every camera is where the picture is taken from (cameras in ECX, seconds).
inline constexpr std::uintptr_t kShowCameras = 0x00409710;

/// The car behind the number that a camera keeps (pointer to the number, cdecl), or null.
inline constexpr std::uintptr_t kVehicle = 0x00410080;

/// Gets a drawn car ready for the next picture, in a race and in the menus (drawn car in ECX).
inline constexpr std::uintptr_t kReadyCar = 0x006FEBD0;

/// Here stands where the list of all cars is, pointers to their records, and how many there are. Which car it is stands in
/// each record.
inline constexpr std::uintptr_t kCars = 0x0122213C;
inline constexpr std::uintptr_t kCarCount = 0x01222144;
inline constexpr std::uintptr_t kNumberInCar = 0x14;

/// What Windows tells the game's window (window in ECX, handle, message, two numbers).
inline constexpr std::uintptr_t kWindowMessage = 0x0084AE70;

/// Asks DirectInput which keys are down, once per picture (keyboard in ECX), and where the keyboard keeps its IDirectInputDevice8.
inline constexpr std::uintptr_t kPollKeyboard = 0x00845360;
inline constexpr std::uintptr_t kDeviceInKeyboard = 0x444;

/// Here stands the address of the object that shows the pictures, null until the game has started. It keeps the game's
/// IDirect3DDevice9.
inline constexpr std::uintptr_t kDisplay = 0x01143798;
inline constexpr std::uintptr_t kDeviceInDisplay = 0xC60;

/// Here stands the address of the game object, null until the game has started. It knows how fast time goes in a race: 1 is normal, the
/// slow motion after a wreck is less.
inline constexpr std::uintptr_t kGame = 0x011AA04C;
inline constexpr std::uintptr_t kSpeedInGame = 0xCB0;

/// Here stands what opens the game's files (Files.hpp), and this reads from one that is open (file in ECX, where to, how many bytes) and says
/// whether it had so many.
inline constexpr std::uintptr_t kFiles = 0x011364FC;
inline constexpr std::uintptr_t kReadFile = 0x00402F50;

/// Here stands where the list of all routes is, pointers to their records, and how many there are; and the number of the chosen one in the rules.
inline constexpr std::uintptr_t kRoutes = 0x011B48F4;
inline constexpr std::uintptr_t kRouteCount = 0x011B48FC;
inline constexpr std::uintptr_t kRouteInRules = 0x6C;

/// The rules of a race, with its grid; and the network: whether it runs, its session, and its halves for races and for parties.
inline constexpr std::uintptr_t kRules = 0x0111EDBC;
inline constexpr std::uintptr_t kNetRunning = 0x011B4528;
inline constexpr std::uintptr_t kNetSession = 0x011B4530;
inline constexpr std::uintptr_t kNetRace = 0x011B4550;
inline constexpr std::uintptr_t kNetParty = 0x011B4554;

/// Once per picture, in the menus as well, between receiving and sending (the network's half for races in ECX, seconds).
inline constexpr std::uintptr_t kNetStep = 0x00B3EAF0;

} // namespace blur::address
