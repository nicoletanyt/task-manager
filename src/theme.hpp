#pragma once

#include <ftxui/component/component_options.hpp>
#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/color.hpp>
#include <functional>
#include <optional>
#include <string>
using namespace ftxui;
using namespace std;

// Kanagawa Dragon. The background is left to the terminal. When colors are
// nested, FTXUI keeps the innermost one, so set states on the content itself.
namespace theme {
inline const Color TEXT = Color::RGB(0xc5, 0xc9, 0xc5);
inline const Color MUTED = Color::RGB(0xa6, 0xa6, 0x9c);
inline const Color FAINT = Color::RGB(0x7a, 0x83, 0x82);
inline const Color BORDER = Color::RGB(0x62, 0x5e, 0x5a);
inline const Color ACCENT = Color::RGB(0x8b, 0xa4, 0xb0);
// the keys in hints
inline const Color KEY = Color::RGB(0xc4, 0xb2, 0x8a);
inline const Color DOING = Color::RGB(0xc4, 0xb2, 0x8a);
inline const Color SUCCESS = Color::RGB(0x8a, 0x9a, 0x7b);
// only for errors and overdue dates
inline const Color ERROR = Color::RGB(0xe4, 0x68, 0x76);

inline const Color ASSIGNED = Color::RGB(0x93, 0x8a, 0xa9);
inline const Color TARGET = Color::RGB(0x7a, 0xa8, 0x9f);
inline const Color DUE = Color::RGB(0xff, 0xa0, 0x66);
// the title and the edge of a task with priority
inline const Color PRIORITY = Color::RGB(0xe6, 0xc3, 0x84);
// from Google Calendar, when the calendar has no color of its own
inline const Color EVENT = Color::RGB(0x65, 0x85, 0x94);

// fills, and the text on top of ACCENT
inline const Color SELECTION = Color::RGB(0x2d, 0x4f, 0x67);
// behind a task with priority
inline const Color PRIORITY_FILL = Color::RGB(0x49, 0x44, 0x3c);
// blocks in the timeline
inline const Color BLOCK = Color::RGB(0x28, 0x27, 0x27);
inline const Color BLOCK_ALTERNATE = Color::RGB(0x39, 0x38, 0x36);
inline const Color ON_ACCENT = Color::RGB(0x18, 0x16, 0x16);

// A color of the theme by its name, such as "blue", or a hex value, such as
// "#8ba4b0". Returns nothing if it is neither.
optional<Color> parseColor(const string &value);
} // namespace theme

// From Nerd Fonts, one column wide each
namespace icons {
inline const string ASSIGNED = "\uf073"; // calendar
inline const string TARGET = "\uf140";   // bullseye
inline const string DUE = "\uf024";      // flag
inline const string OVERDUE = "\uf071";  // warning
inline const string NOTE = "\uf249";     // sticky note
inline const string LOCATION = "\uf041"; // map marker
} // namespace icons

// A rounded frame with the title on the left of its top border, and optional
// info on the right. Doesn't add any padding around the content.
Element panel(const string &title, const string &info, Element content,
              Color frame = theme::BORDER);

// Options shared by every input. Draw the input with inputField().
InputOption inputOption(function<void()> onEnter);

// A labelled input between two rules. An error turns it red and is shown below.
Element inputField(const string &label, Element input,
                   const string &error = "");
