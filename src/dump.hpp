#pragma once

#include "shared.hpp"
#include "textprompt.hpp"
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_base.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>
#include <string>
#include <vector>

struct DumpRow {
    DumpItem *item;
    int depth;
};

// A scratchpad that takes the place of the tasks. It is separate from the todos,
// and saves to its own file after every change.
class DumpView : public ftxui::ComponentBase {
  public:
    DumpView(AppState &state, std::string filename);
    ftxui::Element OnRender() override;
    bool OnEvent(ftxui::Event event) override;
    // Does nothing without unsaved changes. Shows an error and returns false if
    // it fails.
    bool save();

  private:
    AppState &_state;
    std::string _filename;
    std::vector<DumpItem> _items;
    int _selectedIndex = 0;
    bool _hasChanges = false;
    // false when there is a file that can't be read, which is never replaced
    bool _isLoaded = false;

    // for adding and editing
    std::shared_ptr<TextPrompt> _prompt;

    void startAdding();
    void addItem();
    void startEditing();
    void saveTitle();
    void deleteItem();
    void indentItem();
    void unindentItem();
    void movedItem(const DumpItem *item);
    void updateItemsLeft();
    void itemsChanged();
    std::vector<DumpRow> getRows();
    ftxui::Element itemList(const std::vector<DumpRow> &rows);
};

std::shared_ptr<DumpView> CreateDumpView(AppState &state,
                                         const std::string &filename);
