#ifndef UTILS_HPP
#define UTILS_HPP

#include <string>
#include <vector>

std::vector<std::string> splitParams(const std::string &line);
std::vector<std::string> splitList(const std::string &value);
std::string foldCase(const std::string &value);
std::string toUpper(const std::string &value);
std::string toString(std::size_t value);
bool isValidNickname(const std::string &nickname);
bool isValidChannelName(const std::string &name);
bool parseLimit(const std::string &value, std::size_t &limit);

#endif
