#include "smd_parametric/classification.hpp"

#include <algorithm>

namespace smd_parametric {
namespace {
bool matchesAscii(std::string_view text, std::string_view uppercase) {
    return std::ranges::equal(text, uppercase, [](char actual, char expected) {
        if (actual >= 'a' && actual <= 'z') actual = static_cast<char>(actual - 'a' + 'A');
        return actual == expected;
    });
}
} // namespace

EngineeringClassification classifyFilename(std::string_view basename) {
    if (basename.size() <= 4 ||
        basename.find_first_of("<>:\"/\\|?*") != std::string_view::npos ||
        std::ranges::any_of(basename, [](unsigned char c) { return c < 0x20 || c == 0x7f; }) ||
        !matchesAscii(basename.substr(basename.size() - 4), ".SMD")) {
        return EngineeringClassification::Unclassified;
    }
    const auto stem = basename.substr(0, basename.size() - 4);
    const auto token = stem.substr(0, stem.find_first_of("_-"));
    if (matchesAscii(token, "COL") || matchesAscii(token, "ST")) {
        return EngineeringClassification::Column;
    }
    return EngineeringClassification::Unclassified;
}
} // namespace smd_parametric
