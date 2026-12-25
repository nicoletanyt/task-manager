#include "textprompt.hpp"
#include "shared.hpp"
#include "widgets.hpp"
#include <ftxui/component/component.hpp>
using namespace std;
using namespace ftxui;

TextPrompt::TextPrompt(Mode &mode) : _mode(mode) {
    InputOption option;
    option.multiline = false;
    option.cursor_position = &_cursor;
    option.transform = [](InputState state) {
        return state.is_placeholder ? state.element | color(theme::FAINT)
                                    : state.element;
    };
    _input = Input(&_text, &_options.placeholder, option);
    Add(_input);
}

void TextPrompt::open(const PromptOptions &options) {
    _options = options;
    _text = options.text;
    _cursor = _text.size();
    _error = "";
    _isOpen = true;
    _mode = Mode::Insert;
    TakeFocus();
}

void TextPrompt::close() {
    _isOpen = false;
    _mode = Mode::Normal;
}

void TextPrompt::clear() {
    _text = "";
    _cursor = 0;
    _error = "";
}

Element TextPrompt::OnRender() {
    return _isOpen ? inputField(_options.label, _input->Render(), _error)
                   : emptyElement();
}

bool TextPrompt::OnEvent(Event event) {
    if (!_isOpen)
        return false;
    if (event == Event::Escape) {
        close();
        return true;
    }
    // Submits right away. The on_enter of an input only runs after the events
    // that are waiting, such as the rest of a pasted text.
    if (event == Event::Return) {
        // a copy, since it can open the prompt again
        function<void()> onSubmit = _options.onSubmit;
        onSubmit();
        return true;
    }

    string before = _text;
    bool isHandled = _input->OnEvent(event);
    if (_text != before)
        _error = "";
    return isHandled;
}
