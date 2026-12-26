#pragma once
// Where the pages come from:
//
//   blurcef://car<its number>/dash.html    the file dash.html in the folder BlurCef of the car's add-on
//   blurcef://scripts/menu/menu.html       the file menu.html in the folder menu, in the folder of the player's scripts
//
// Only the plugin in the game knows these files, and it gives no others. Any other address leads nowhere.

#include "Link.hpp"

#include "include/cef_request_handler.h"
#include "include/cef_scheme.h"

namespace blurcef {

inline constexpr char kScheme[] = "blurcef";

CefRefPtr<CefSchemeHandlerFactory> filesOfGame(Link& link);

/// Lets a page get the files that lie beside its own, and what it has made itself. Nothing else goes through. `page` is its address.
CefRefPtr<CefResourceRequestHandler> guard(const std::string& page);

bool isAllowed(const CefString& address, const std::string& page);

} // namespace blurcef
