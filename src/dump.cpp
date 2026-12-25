#include "dump.hpp"
#include "file.hpp"
#include "taskfile.hpp"
#include "taskstyle.hpp"
#include "widgets.hpp"
#include <algorithm>
#include <ftxui/component/app.hpp>
using namespace std;
using namespace ftxui;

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
                                 "Could not load " + fileName(_filename));
}

Element DumpView::OnRender() {
    Element input = _prompt->isOpen()
                        ? vbox({separatorEmpty(), _prompt->Render()})
                        : emptyElement();

    int done = count_if(_items.begin(), _items.end(),
                        [](const DumpItem &item) { return item.isDone; });
    return viewPanel("[4] task dump",
                     to_string(done) + "/" + to_string(_items.size()) + " done",
                     vbox({itemList(), filler(), input}),
                     _state.activePanel == PanelID::Dump);
}

Element DumpView::itemList() {
    if (_items.empty())
        return emptyMessage("Nothing here yet. Press a to dump a thought");

    bool isActive = _state.activePanel == PanelID::Dump;
    vector<ListItem> rows;
    for (int i = 0; i < (int)_items.size(); i++) {
        const DumpItem &item = _items[i];
        Element title = paragraph(item.title) |
                        color(titleColor(item.isDone, item.isPriority));
        if (i == _selectedIndex && isActive)
            title |= bold;
        TaskStatus status = item.isDone ? TaskStatus::Done : TaskStatus::Todo;
        rows.push_back({.content = hbox({statusIcon(status), title | flex}),
                        .isDone = item.isDone,
                        .isPriority = item.isPriority});
    }
    return selectableList(rows, _selectedIndex, isActive);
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
                                 "Could not save to " + fileName(_filename));
    return isWritten;
}

shared_ptr<DumpView> CreateDumpView(AppState &state, const string &filename) {
    return Make<DumpView>(state, filename);
}
