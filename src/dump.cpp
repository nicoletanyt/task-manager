#include "dump.hpp"
#include "theme.hpp"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>

// checkboxes before the title in the file, the same as for todos
static const string TODO_PREFIX = "[ ] ";
static const string DONE_PREFIX = "[x] ";
// on its own line, below an item with priority
static const string PRIORITY_LINE = "\t@priority";

static bool isBlank(const string &value) {
    return value.find_first_not_of(" \t\r") == string::npos;
}

DumpView::DumpView(AppState &state, string filename)
    : _state(state), _filename(filename) {
    InputOption option = inputOption([this]() { submitInput(); });
    option.cursor_position = &_inputCursor;
    _input = Input(&_inputText, "What's on your mind?", option);
    Add(_input);

    _isLoaded = load();
    if (!_isLoaded)
        _state.notification.show(NotificationType::Error,
                                 "Could not load " + _filename);
}

Element DumpView::OnRender() {
    bool isTyping = _state.mode == Mode::Insert &&
                    _state.focusedInput == InputID::DumpItem;
    Element input = isTyping ? vbox({separatorEmpty(),
                                     inputField(_isEditing ? "edit" : "dump",
                                                _input->Render())})
                             : emptyElement();

    int done = count_if(_items.begin(), _items.end(),
                        [](const DumpItem &item) { return item.isDone; });
    return panel("[4] task dump",
                 to_string(done) + "/" + to_string(_items.size()) + " done",
                 hbox({text(" "), vbox({itemList(), filler(), input}) | flex,
                       text(" ")}),
                 _state.activePanel == PanelID::Dump ? theme::ACCENT
                                                     : theme::BORDER);
}

// drawn like the list of tasks, with a box around the selected item that takes
// the place of the blank lines next to it
Element DumpView::itemList() {
    if (_items.empty())
        return text(" Nothing here yet. Press a to dump a thought") |
               color(theme::FAINT);

    bool isActive = _state.activePanel == PanelID::Dump;
    Elements elements;
    bool needsGap = true;
    for (int i = 0; i < (int)_items.size(); i++) {
        const DumpItem &item = _items[i];
        bool isSelected = i == _selectedIndex;
        Color titleColor = item.isDone       ? theme::FAINT
                           : item.isPriority ? theme::PRIORITY
                                             : theme::TEXT;
        Element title = paragraph(item.title) | color(titleColor);
        if (isSelected && isActive)
            title |= bold;

        // the edge takes the place of the padding, so that nothing moves
        Element edge = item.isPriority
                           ? separatorCharacter("▌") | color(titleColor)
                           : text(" ");
        Element row = hbox(
            {edge,
             statusIcon(item.isDone ? TaskStatus::Done : TaskStatus::Todo),
             title | flex, text(" ")});
        if (item.isPriority && !item.isDone)
            row |= bgcolor(theme::PRIORITY_FILL);
        if (isSelected) {
            row |= borderStyled(DASHED, isActive ? theme::TEXT : theme::BORDER);
            row |= focus;
        } else {
            if (needsGap)
                elements.push_back(separatorEmpty());
            row = hbox({text(" "), row | flex, text(" ")});
        }
        elements.push_back(row | notflex);
        needsGap = !isSelected;
    }
    if (needsGap)
        elements.push_back(separatorEmpty());

    // scroll to keep the selected item visible when the list is too tall
    return vbox(elements) | yframe | yflex_shrink;
}

bool DumpView::OnEvent(Event event) {
    if (_state.mode == Mode::Insert)
        return _input->OnEvent(event);

    if (event == Event::a) {
        openInput(false);
        return true;
    }
    // the other keys are for the selected item
    if (_items.empty())
        return false;

    int lastIndex = (int)_items.size() - 1;
    if (event == Event::j) {
        _selectedIndex = min(_selectedIndex + 1, lastIndex);
    } else if (event == Event::k) {
        _selectedIndex = max(_selectedIndex - 1, 0);
    } else if (event == Event::e) {
        openInput(true);
    } else if (event == Event::x) {
        _items[_selectedIndex].isDone = !_items[_selectedIndex].isDone;
        itemsChanged();
    } else if (event == Event::p) {
        _items[_selectedIndex].isPriority = !_items[_selectedIndex].isPriority;
        itemsChanged();
    } else if (event == Event::d) {
        _items.erase(_items.begin() + _selectedIndex);
        _selectedIndex = max(min(_selectedIndex, lastIndex - 1), 0);
        itemsChanged();
    } else {
        return false;
    }
    return true;
}

void DumpView::openInput(bool isEditing) {
    _isEditing = isEditing;
    _inputText = isEditing ? _items[_selectedIndex].title : "";
    _inputCursor = _inputText.size();
    _state.mode = Mode::Insert;
    _state.focusedInput = InputID::DumpItem;
    _input->TakeFocus();
}

void DumpView::submitInput() {
    // an empty title adds nothing, or keeps the old one
    if (isBlank(_inputText)) {
        _state.mode = Mode::Normal;
        return;
    }

    if (_isEditing) {
        _items[_selectedIndex].title = _inputText;
        _state.mode = Mode::Normal;
    } else {
        _items.push_back({.title = _inputText});
        _selectedIndex = (int)_items.size() - 1;
        // stays open, to add several in a row
        _inputText = "";
        _inputCursor = 0;
    }
    itemsChanged();
}

void DumpView::itemsChanged() {
    _hasChanges = true;
    save();
}

// one line per item, and one below it if it has priority. Without a file, the dump is just empty.
bool DumpView::load() {
    ifstream file(_filename);
    if (!file.is_open()) {
        error_code error;
        return !filesystem::exists(_filename, error) && !error;
    }

    string line;
    while (getline(file, line)) {
        if (isBlank(line))
            continue;
        if (!_items.empty() && line == PRIORITY_LINE) {
            _items.back().isPriority = true;
            continue;
        }
        // lines without a checkbox are plain titles that are still to do
        DumpItem item = {.title = line};
        for (const string &prefix : {TODO_PREFIX, DONE_PREFIX}) {
            if (line.rfind(prefix, 0) == 0) {
                item.title = line.substr(prefix.size());
                item.isDone = prefix == DONE_PREFIX;
                break;
            }
        }
        _items.push_back(item);
    }
    return !file.bad();
}

bool DumpView::save() {
    if (!_hasChanges)
        return true;

    // replaces the file at once, so that a failed write can't lose the old one
    string temporary = _filename + ".tmp";
    bool isWritten = false;
    if (_isLoaded) {
        ofstream file(temporary);
        for (const DumpItem &item : _items) {
            file << (item.isDone ? DONE_PREFIX : TODO_PREFIX) << item.title
                 << "\n";
            if (item.isPriority)
                file << PRIORITY_LINE << "\n";
        }
        file.close();
        isWritten = !file.fail() &&
                    rename(temporary.c_str(), _filename.c_str()) == 0;
    }

    if (isWritten)
        _hasChanges = false;
    else
        _state.notification.show(NotificationType::Error,
                                 "Could not save to " + _filename);
    return isWritten;
}

shared_ptr<DumpView> CreateDumpView(AppState &state, const string &filename) {
    return Make<DumpView>(state, filename);
}
