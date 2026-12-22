#include "engine/UciOption.hpp"
#include <sstream>
#include <vector>

namespace lca {

bool UciOption::parseLine(const std::string& line, UciOption& out) {
    if (line.rfind("option ", 0) != 0) return false;

    std::istringstream iss(line);
    std::vector<std::string> tokens;
    std::string tok;
    while (iss >> tok) tokens.push_back(tok);

    auto findKw = [&](const std::string& kw, size_t start = 0) -> size_t {
        for (size_t i = start; i < tokens.size(); ++i) {
            if (tokens[i] == kw) return i;
        }
        return tokens.size();
    };

    size_t nameIdx = findKw("name", 1);
    size_t typeIdx = findKw("type", nameIdx + 1);
    if (nameIdx >= tokens.size() || typeIdx >= tokens.size() || typeIdx + 1 >= tokens.size()) {
        return false;
    }

    out = UciOption{};
    for (size_t i = nameIdx + 1; i < typeIdx; ++i) {
        if (!out.name.empty()) out.name += " ";
        out.name += tokens[i];
    }

    const std::string& typeStr = tokens[typeIdx + 1];
    if (typeStr == "check")       out.type = UciOptionType::Check;
    else if (typeStr == "spin")   out.type = UciOptionType::Spin;
    else if (typeStr == "combo")  out.type = UciOptionType::Combo;
    else if (typeStr == "button") out.type = UciOptionType::Button;
    else                          out.type = UciOptionType::String;

    auto isKeyword = [](const std::string& t) {
        return t == "default" || t == "min" || t == "max" || t == "var";
    };

    for (size_t i = typeIdx + 2; i < tokens.size(); ++i) {
        if (tokens[i] == "default") {
            std::string val;
            size_t j = i + 1;
            while (j < tokens.size() && !isKeyword(tokens[j])) {
                if (!val.empty()) val += " ";
                val += tokens[j];
                ++j;
            }
            out.defaultValue = val;
            out.currentValue = val;
            i = j - 1;
        } else if (tokens[i] == "min" && i + 1 < tokens.size()) {
            try { out.minVal = std::stoi(tokens[i + 1]); } catch (...) {}
            ++i;
        } else if (tokens[i] == "max" && i + 1 < tokens.size()) {
            try { out.maxVal = std::stoi(tokens[i + 1]); } catch (...) {}
            ++i;
        } else if (tokens[i] == "var") {
            std::string v;
            size_t j = i + 1;
            while (j < tokens.size() && !isKeyword(tokens[j])) {
                if (!v.empty()) v += " ";
                v += tokens[j];
                ++j;
            }
            if (!v.empty()) out.comboVars.push_back(v);
            i = j - 1;
        }
    }
    return !out.name.empty();
}

} // namespace lca
