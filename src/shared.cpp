#include "shared.hpp"
#include <ftxui/component/component_options.hpp>
#include <string>
using namespace std;

string modeToString(Mode mode) {
    switch (mode) {
    case Mode::Normal:
        return "Normal";
    case Mode::Insert:
        return "Insert";
    }
}

function<Element(InputState)> inputFocusStyle(Mode &mode, InputID &focused,
                                              InputID self) {
    return [&mode, &focused, self](InputState state) {
        if (focused == self && mode == Mode::Insert) {
            state.element |= bgcolor(Color::Black);
        } else {
            state.element |= bgcolor(Color::Grey15);
        }
        return state.element;
    };
}
