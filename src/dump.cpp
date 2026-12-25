#include "dump.hpp"
#include "file.hpp"
#include "taskfile.hpp"
#include "taskstyle.hpp"
#include "theme.hpp"
#include <algorithm>
#include <ftxui/component/app.hpp>

DumpView::DumpView(AppState &state, string filename)
    : _state(state), _filename(filename),
      _prompt(Make<TextPrompt>(state.mode)) {
    Add(_prompt);

    optional<string> content = loadFile(_filename);
    _isLoaded = content.has_value();
    if (_isLoaded)
        _items = parseDump(*content);
    else
        _state.notification.show(NotificationType::Error,
                                 "Could not load " + _filename);
}

Element DumpView::OnRender() {
    Element input = _prompt->isOpen()
                        ? vbox({separatorEmpty(), _prompt->Render()})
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
        return _prompt->OnEvent(event);

    if (event == Event::a) {
        startAdding();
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
        startEditing();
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

void DumpView::startAdding() {
    _prompt->open({.label = "dump",
                   .placeholder = "What's on your mind?",
                   .onSubmit = [this] { addItem(); }});
}

void DumpView::addItem() {
    if (isBlank(_prompt->text())) {
        // An empty line closes it, but not in the middle of a pasted text. This
        // runs after the events that are waiting.
        App::PostEventOrExecute([this] {
            if (isBlank(_prompt->text()))
                _prompt->close();
        });
        return;
    }
    _items.push_back({.title = _prompt->text()});
    _selectedIndex = (int)_items.size() - 1;
    // stays open, to add several in a row
    _prompt->clear();
    itemsChanged();
}

void DumpView::startEditing() {
    _prompt->open({.label = "edit",
                   .placeholder = "What's on your mind?",
                   .text = _items[_selectedIndex].title,
                   .onSubmit = [this] { saveTitle(); }});
}

void DumpView::saveTitle() {
    _prompt->close();
    // an empty title keeps the old one
    if (isBlank(_prompt->text()))
        return;
    _items[_selectedIndex].title = _prompt->text();
    itemsChanged();
}

void DumpView::itemsChanged() {
    _hasChanges = true;
    save();
}

bool DumpView::save() {
    if (!_hasChanges)
        return true;

    bool isWritten =
        _isLoaded && writeFileAtomically(_filename, formatDump(_items));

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
