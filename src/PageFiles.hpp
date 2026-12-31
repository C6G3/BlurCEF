#pragma once
// Where the files of the pages come from. The player's own pages are in the folder of his scripts, and an add-on has its pages in a folder BlurCef. A page
// can also be one of another add-on: "hud/clock.html" is clock.html in the folder BlurCef of the add-on hud. BlurAddOns has the files of all of them in
// one tree (BlurFiles.hpp). Out of that a page gets what is in these folders, and nothing else.

#include <cstdint>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <string>

namespace blurcef {

/// A file in a folder, but none beside it, whatever the name says.
std::optional<std::string> fileIn(const std::filesystem::path& folder, const std::string& name);

class PageFiles {
public:
    /// `ofScripts` is the folder with the player's scripts and pages.
    explicit PageFiles(std::filesystem::path ofScripts) : m_ofScripts(std::move(ofScripts)) {}

    /// The number of an add-on that has no car: in addresses it stands where a car has its own. It is always the same one for a name, because the browser
    /// keeps what pages remember by their addresses.
    std::uint32_t ownerFor(const std::string& addOn);

    /// `owner`: the number of a car or of an add-on, or kOfScripts. Nothing when there is no such file.
    std::optional<std::string> read(std::uint32_t owner, const std::string& file) const;

private:
    std::filesystem::path m_ofScripts;
    mutable std::mutex m_mutex;
    std::map<std::uint32_t, std::string> m_addOns; ///< those that have no car
};

} // namespace blurcef
