#include "tasks.hpp"
#include <ftxui/component/component.hpp>
#include <ftxui/dom/elements.hpp>

Element TaskView::OnRender() {
    return vbox({text("Todo 1") | bold, taskList()}) | borderEmpty;
}

bool TaskView::OnEvent(Event event) {
    if (event == Event::a) {
        // create new todo
        createNewTodo();
        return true;
    }
    return false;
}

void TaskView::createNewTodo() {};

Element TaskView::taskList() {
    Elements elements;

    for (Todo &todo : _todos) {
        elements.push_back(text(todo.title));
    }
    return vflow(elements);
}

Component CreateTaskView(std::vector<Todo> &todos) {
    // return Renderer(
    //     [=] {});

    return Make<TaskView>(todos);
}
