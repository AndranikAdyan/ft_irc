#include "utils.hpp"

#include <cstdlib>
#include <sstream>

// Splits "CMD a b :last param" into {"CMD", "a", "b", "last param"}.
// A leading ":prefix" sent by the client is ignored.
std::vector<std::string> splitParams(const std::string &line) {
    std::vector<std::string> params;
    std::size_t pos = 0;
    if (!line.empty() && line[0] == ':') {
        pos = line.find(' ');
        if (pos == std::string::npos)
            return params;
    }
    while (pos < line.size()) {
        while (pos < line.size() && line[pos] == ' ')
            ++pos;
        if (pos >= line.size())
            break;
        if (line[pos] == ':' && !params.empty()) {
            params.push_back(line.substr(pos + 1));
            break;
        }
        std::size_t space = line.find(' ', pos);
        if (space == std::string::npos)
            space = line.size();
        params.push_back(line.substr(pos, space - pos));
        pos = space;
    }
    return params;
}

std::vector<std::string> splitList(const std::string &value) {
    std::vector<std::string> items;
    std::size_t start = 0;
    while (start <= value.size()) {
        std::size_t comma = value.find(',', start);
        if (comma == std::string::npos)
            comma = value.size();
        if (comma > start)
            items.push_back(value.substr(start, comma - start));
        start = comma + 1;
    }
    return items;
}

// IRC treats []\^ as the uppercase forms of {}|~ (RFC 2812, section 2.2).
std::string foldCase(const std::string &value) {
    std::string result = value;
    for (std::size_t i = 0; i < result.size(); ++i) {
        char character = result[i];
        if (character >= 'A' && character <= 'Z')
            result[i] = static_cast<char>(character + ('a' - 'A'));
        else if (character == '[')
            result[i] = '{';
        else if (character == ']')
            result[i] = '}';
        else if (character == '\\')
            result[i] = '|';
        else if (character == '^')
            result[i] = '~';
    }
    return result;
}

std::string toUpper(const std::string &value) {
    std::string result = value;
    for (std::size_t i = 0; i < result.size(); ++i) {
        if (result[i] >= 'a' && result[i] <= 'z')
            result[i] = static_cast<char>(result[i] - 'a' + 'A');
    }
    return result;
}

std::string toString(std::size_t value) {
    std::ostringstream stream;
    stream << value;
    return stream.str();
}

bool isValidNickname(const std::string &nickname) {
    static const std::string special = "[]\\`_^{|}";
    if (nickname.empty() || nickname.size() > 30)
        return false;
    for (std::size_t i = 0; i < nickname.size(); ++i) {
        char character = nickname[i];
        bool letter = (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z');
        bool digit = character >= '0' && character <= '9';
        bool isSpecial = special.find(character) != std::string::npos;
        if (i == 0 && !letter && !isSpecial)
            return false;
        if (!letter && !digit && !isSpecial && character != '-')
            return false;
    }
    return true;
}

bool isValidChannelName(const std::string &name) {
    if (name.size() < 2 || name.size() > 50 || name[0] != '#')
        return false;
    for (std::size_t i = 1; i < name.size(); ++i) {
        unsigned char character = static_cast<unsigned char>(name[i]);
        if (character <= 0x20 || character == ',' || character == 0x07)
            return false;
    }
    return true;
}

bool parseLimit(const std::string &value, std::size_t &limit) {
    if (value.empty() || value.size() > 9)
        return false;
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] < '0' || value[i] > '9')
            return false;
    }
    limit = static_cast<std::size_t>(std::strtoul(value.c_str(), 0, 10));
    return limit > 0;
}
