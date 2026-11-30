#pragma once

#include <string_view>

namespace smd_parametric {
enum class EngineeringClassification { Unclassified, Column };

// ASCII case-insensitive COL or ST initial stem token and .smd extension.
// Accepts a basename only and performs no filesystem access.
EngineeringClassification classifyFilename(std::string_view basename);
} // namespace smd_parametric
