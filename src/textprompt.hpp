#pragma once

#include <ftxui/component/component_base.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>
#include <functional>
#include <string>
using namespace ftxui;
using namespace std;

enum class Mode;

struct PromptOptions {
    string label;
    string placeholder;
    // what to start with
    string text = "";
    // Called on enter. It has to call close(), or setError() to keep the text
    // so that it can be corrected.
    function<void()> onSubmit;
};

// A line of text to type in. The app is in the insert mode while it is open, and
// escape closes it without submitting. Draws nothing while it is closed.
class TextPrompt : public ftxui::ComponentBase {
  public:
    TextPrompt(Mode &mode);

    void open(const PromptOptions &options);
    void close();
    bool isOpen() const { return _isOpen; }

    const string &text() const { return _text; }
    // to type another one
    void clear();
    // shown until the text changes
    void setError(const string &error) { _error = error; }

    Element OnRender() override;
    bool OnEvent(Event event) override;

  private:
    Mode &_mode;
    Component _input;
    PromptOptions _options;
    string _text = "";
    int _cursor = 0;
    string _error = "";
    bool _isOpen = false;
};
