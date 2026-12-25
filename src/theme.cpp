#include "theme.hpp"
#include <algorithm>
#include <map>
using namespace std;
using namespace ftxui;

optional<Color> theme::parseColor(const string &value) {
    static const map<string, string> NAMES = {
        {"red", "#c4746e"},    {"orange", "#b6927b"}, {"yellow", "#c4b28a"},
        {"green", "#87a987"},  {"aqua", "#8ea4a2"},   {"teal", "#949fb5"},
        {"blue", "#658594"},   {"violet", "#8992a7"}, {"pink", "#a292a3"},
        {"ash", "#737c73"}};
    string hex = value;
    for (char &c : hex)
        c = tolower((unsigned char)c);
    auto named = NAMES.find(hex);
    if (named != NAMES.end())
        hex = named->second;
    if (hex.size() != 7 || hex[0] != '#' ||
        !all_of(hex.begin() + 1, hex.end(),
                [](unsigned char c) { return isxdigit(c); }))
        return nullopt;
    int color = stoi(hex.substr(1), nullptr, 16);
    return Color::RGB(color >> 16, color >> 8 & 0xff, color & 0xff);
}
