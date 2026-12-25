#include "taskstyle.hpp"
#include "theme.hpp"
using namespace std;
using namespace ftxui;

Element statusIcon(TaskStatus status) {
    switch (status) {
    case TaskStatus::Doing:
        return text("◐ ") | color(theme::DOING);
    case TaskStatus::Done:
        return text("✓ ") | color(theme::SUCCESS);
    default:
        return text("○ ") | color(theme::MUTED);
    }
}

Color dateFieldColor(DateField field) {
    switch (field) {
    case DateField::Assigned:
        return theme::ASSIGNED;
    case DateField::Target:
        return theme::TARGET;
    default:
        return theme::DUE;
    }
}

string dateFieldIcon(DateField field) {
    switch (field) {
    case DateField::Assigned:
        return icons::ASSIGNED;
    case DateField::Target:
        return icons::TARGET;
    default:
        return icons::DUE;
    }
}

string dateLabel(const Todo &todo, DateField field, const Date &today) {
    return isOverdue(todo, field, today) ? "overdue" : dateFieldLabel(field);
}

Color dateColor(const Todo &todo, DateField field, const Date &today) {
    return isOverdue(todo, field, today) ? theme::ERROR : dateFieldColor(field);
}

string dateIcon(const Todo &todo, DateField field, const Date &today) {
    return isOverdue(todo, field, today) ? icons::OVERDUE
                                         : dateFieldIcon(field);
}
