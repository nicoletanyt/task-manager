#include "tasks.hpp"
#include "shared.hpp"
#include <ftxui/component/component.hpp>
#include <ftxui/dom/elements.hpp>

Element TaskView::OnRender() {
    Element title = text("Tasks") | bold | center;
    Element modeIndicator = text(modeToString(_mode));

    return vbox({title, taskList(), filler(),
                 _isNewTodo ? _input->Render() : emptyElement(),
                 modeIndicator | borderEmpty}) |
           borderEmpty;
}

bool TaskView::OnEvent(Event event) {
    switch (_mode) {
    case Mode::Normal: {
        if (event == Event::a) {
            _isNewTodo = true;
            _mode = Mode::Insert;
            _input->TakeFocus();
            return true;
        } else {
            _isNewTodo = false;
        }
        break;
    }
    case Mode::Insert: {
        if (_input->Focused() && event == Event::Escape) {
            createNewTodo();
        }
        return ComponentBase::OnEvent(event);
    }
    }
    return false;
}

void TaskView::createNewTodo() {
    _todos.push_back({"[ ] " + newTodo, false});
    newTodo = "";
    _isNewTodo = false;
};

Element TaskView::taskList() {
    Elements elements;

    for (Todo &todo : _todos) {
        elements.push_back(text(todo.title));
    }
    return vflow(elements);
}

Component CreateTaskView(std::vector<Todo> &todos, Mode &mode) {
    return Make<TaskView>(todos, mode);
}
