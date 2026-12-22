#pragma once

#include <string>
#include <vector>

namespace lca {

enum class UciOptionType {
    Check,
    Spin,
    Combo,
    Button,
    String
};

struct UciOption {
    std::string name;
    UciOptionType type = UciOptionType::String;
    std::string defaultValue;
    std::string currentValue;
    int minVal = 0;
    int maxVal = 0;
    std::vector<std::string> comboVars;

    static bool parseLine(const std::string& line, UciOption& out);
};

} // namespace lca
