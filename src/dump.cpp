#include "dump.hpp"
#include "file.hpp"
#include "listkeys.hpp"
#include "righttabs.hpp"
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
    updateItemsLeft();
}

static void addRows(vector<DumpRow> &rows, vector<DumpItem> &items, int depth) {
    for (DumpItem &item : items) {
        rows.push_back({&item, depth});
        addRows(rows, item.subtasks, depth + 1);
    }
}

// all of the items in order, since they can't be folded
vector<DumpRow> DumpView::getRows() {
    vector<DumpRow> rows;
    addRows(rows, _items, 0);
    return rows;
}

static int countSubtasks(const DumpItem &item) {
    int count = item.subtasks.size();
    for (const DumpItem &sub : item.subtasks)
        count += countSubtasks(sub);
    return count;
}

Element DumpView::OnRender() {
    Element input = _prompt->isOpen()
                        ? vbox({separatorEmpty(), _prompt->Render()})
                        : emptyElement();

    vector<DumpRow> rows = getRows();
    int done = count_if(rows.begin(), rows.end(),
                        [](const DumpRow &row) { return row.item->isDone; });
    Element view = rightPanel(
        _state, to_string(done) + "/" + to_string(rows.size()) + " done",
        vbox({itemList(rows), filler(), input}));

    if (_state.mode != Mode::Confirm || rows.empty())
        return view;
    const DumpItem &selected = *rows[_selectedIndex].item;
    return dbox({view, deleteConfirmation(selected.title,
                                          countSubtasks(selected)) |
                           center});
}

Element DumpView::itemList(const vector<DumpRow> &rows) {
    if (rows.empty())
        return emptyMessage("Nothing here yet. Press a to dump a thought");

    bool isActive = _state.activePanel == PanelID::Dump;
    vector<ListItem> listItems;
    for (int i = 0; i < (int)rows.size(); i++) {
        const DumpItem &item = *rows[i].item;
        Element title = paragraph(item.title) |
                        color(titleColor(item.isDone, item.isPriority));
        if (i == _selectedIndex && isActive)
            title |= bold;
        TaskStatus status = item.isDone ? TaskStatus::Done : TaskStatus::Todo;
        listItems.push_back(
            {.content = hbox({text(string(rows[i].depth * 2, ' ')),
                              statusIcon(status), title | flex}),
             .isDone = item.isDone,
             .isPriority = item.isPriority});
    }
    return selectableList(listItems, _selectedIndex, isActive);
}

bool DumpView::OnEvent(Event event) {
    if (_state.mode == Mode::Insert)
        return _prompt->OnEvent(event);

    if (_state.mode == Mode::Confirm) {
        if (event == Event::y) {
            _state.mode = Mode::Normal;
            deleteItem();
        } else if (event == Event::n || event == Event::Escape) {
            _state.mode = Mode::Normal;
        }
        // the other keys do nothing until it is answered
        return true;
    }

    if (event == Event::a) {
        startAdding();
        return true;
    }
    // the other keys are for the selected item
    vector<DumpRow> rows = getRows();
    if (rows.empty())
        return false;

    if (moveSelection(_state, event, rows.size(), _selectedIndex))
        return true;

    DumpItem &selected = *rows[_selectedIndex].item;
    if (event == Event::e) {
        startEditing();
    } else if (event == Event::y) {
        copyTitle(_state, selected.title);
    } else if (event == Event::m) {
        indentItem();
    } else if (event == Event::M) {
        unindentItem();
    } else if (event == Event::x) {
        selected.isDone = !selected.isDone;
        itemsChanged();
    } else if (event == Event::p) {
        selected.isPriority = !selected.isPriority;
        itemsChanged();
    } else if (event == Event::d) {
        // only asks when there is more to lose than the item itself
        if (selected.subtasks.empty())
            deleteItem();
        else
            _state.mode = Mode::Confirm;
    } else {
        return false;
    }
    return true;
}

void DumpView::deleteItem() {
    removeTodo(_items, getRows()[_selectedIndex].item);
    _selectedIndex = max(min(_selectedIndex, (int)getRows().size() - 1), 0);
    itemsChanged();
}

// makes it a subtask of the row above
void DumpView::indentItem() {
    if (_selectedIndex < 1)
        return;
    vector<DumpRow> rows = getRows();
    movedItem(moveUnder(_items, rows[_selectedIndex].item,
                        rows[_selectedIndex - 1].item));
}

// moves it to right after its parent
void DumpView::unindentItem() {
    movedItem(moveOut(_items, getRows()[_selectedIndex].item));
}

// selects and saves it where it is now, or does nothing if it couldn't move
void DumpView::movedItem(const DumpItem *item) {
    if (item == nullptr)
        return;
    vector<DumpRow> rows = getRows();
    for (size_t i = 0; i < rows.size(); i++) {
        if (rows[i].item == item)
            _selectedIndex = i;
    }
    itemsChanged();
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
    _selectedIndex = (int)getRows().size() - 1;
    // stays open, to add several in a row
    _prompt->clear();
    itemsChanged();
}

void DumpView::startEditing() {
    _prompt->open({.label = "edit",
                   .placeholder = "What's on your mind?",
                   .text = getRows()[_selectedIndex].item->title,
                   .onSubmit = [this] { saveTitle(); }});
}

void DumpView::saveTitle() {
    _prompt->close();
    // an empty title keeps the old one
    if (isBlank(_prompt->text()))
        return;
    getRows()[_selectedIndex].item->title = _prompt->text();
    itemsChanged();
}

void DumpView::updateItemsLeft() {
    vector<DumpRow> rows = getRows();
    _state.dumpItemsLeft =
        count_if(rows.begin(), rows.end(),
                 [](const DumpRow &row) { return !row.item->isDone; });
}

void DumpView::itemsChanged() {
    updateItemsLeft();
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
