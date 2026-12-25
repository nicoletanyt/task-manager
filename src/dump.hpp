#pragma once

#include "shared.hpp"
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_base.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>
#include <string>
#include <vector>
using namespace ftxui;
using namespace std;

struct DumpItem {
    string title;
    bool isDone = false;
    // kept when the item is done, the same as for todos
    bool isPriority = false;
};

// A scratchpad that takes the place of the tasks. It is separate from the todos,
// and saves to its own file after every change.
class DumpView : public ftxui::ComponentBase {
  public:
    DumpView(AppState &state, string filename);
    Element OnRender() override;
    bool OnEvent(Event event) override;
    // Does nothing without unsaved changes. Shows an error and returns false if
    // it fails.
    bool save();

  private:
    AppState &_state;
    string _filename;
    vector<DumpItem> _items;
    int _selectedIndex = 0;
    bool _hasChanges = false;
    // false when there is a file that can't be read, which is never replaced
    bool _isLoaded = false;

    // for adding and editing, which can't happen at the same time
    Component _input;
    string _inputText = "";
    int _inputCursor = 0;
    bool _isEditing = false;

    void openInput(bool isEditing);
    void submitInput();
    void itemsChanged();
    bool load();
    Element itemList();
};

shared_ptr<DumpView> CreateDumpView(AppState &state, const string &filename);
