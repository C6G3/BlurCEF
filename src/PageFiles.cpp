#include "PageFiles.hpp"

#include "AddOn.hpp"
#include "BlurFiles.hpp"
#include "Protocol.hpp"

#include <cctype>
#include <fstream>
#include <iterator>
#include <string_view>
#include <vector>

namespace blurcef {
namespace {

constexpr std::string_view kKind = "BlurCef"; ///< the folder of an add-on with its pages

/// Out of the tree with the files of all add-ons. `addOn`: the one that may leave out its name; empty: none.
std::optional<std::string> sharedFile(const std::string& addOn, const std::string& file)
{
    const std::string kind(kKind);
    const std::optional<std::string> place = blurfiles::find(kind, file, addOn);
    if (!place || _strnicmp(place->c_str(), (kind + "\\").c_str(), kind.size() + 1) != 0) // it is somewhere else
        return std::nullopt;
    const std::optional<std::vector<char>> content = blurfiles::read(*place);
    return content ? std::optional(std::string(content->begin(), content->end())) : std::nullopt;
}

} // namespace

std::optional<std::string> fileIn(const std::filesystem::path& folder, const std::string& name)
{
    const std::filesystem::path file(std::u8string(name.begin(), name.end()));
    if (name.empty() || name.find(':') != std::string::npos || !file.is_relative() || file.has_root_directory())
        return std::nullopt;
    for (const std::filesystem::path& part : file)
        if (part.wstring().find_first_not_of(L". ") == std::wstring::npos) // "..", and what Windows takes for that
            return std::nullopt;
    std::ifstream stream(folder / file, std::ios::binary);
    if (!stream)
        return std::nullopt;
    return std::string(std::istreambuf_iterator<char>(stream), {});
}

std::uint32_t PageFiles::ownerFor(const std::string& addOn)
{
    std::uint32_t number = 2166136261u; // FNV-1a. A car has as good as never the same one: there are four billion
    for (const char letter : addOn)
        number = (number ^ static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(letter)))) * 16777619u;
    number = number != kOfScripts ? number : 1;
    const std::scoped_lock lock(m_mutex);
    m_addOns[number] = addOn;
    return number;
}

std::optional<std::string> PageFiles::read(std::uint32_t owner, const std::string& file) const
{
    std::string addOn;
    {
        const std::scoped_lock lock(m_mutex);
        if (const auto found = m_addOns.find(owner); found != m_addOns.end())
            addOn = found->second;
    }
    if (owner == kOfScripts) {
        if (std::optional<std::string> own = fileIn(m_ofScripts, file))
            return own;
    } else if (addOn.empty()) {
        if (std::optional<std::string> ofCar = fileOfAddOn(owner, std::string(kKind) + "\\" + file)) // also of a car that another player has brought
            return ofCar;
        addOn = blurfiles::ofCar(static_cast<int>(owner)).value_or("");
    }
    return sharedFile(addOn, file);
}

} // namespace blurcef
