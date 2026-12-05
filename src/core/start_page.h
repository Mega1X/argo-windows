// The page a new tab opens on: a greeting over Argo's start glow. It is built
// into the app as a data: address, so a new tab asks nothing of the network.
#pragma once

#include <string>
#include <string_view>

namespace argo::core {

// A greeting for the hour (0-23). `seed` picks among the hour's greetings so it
// changes each time.
std::string Greeting(int hour, unsigned seed);

// The start page for a greeting, as an address a tab can load.
std::string StartPageUrl(std::string_view greeting);

// True for an address StartPageUrl made. The address bar shows it as empty.
bool IsStartPage(std::string_view url);

}  // namespace argo::core
