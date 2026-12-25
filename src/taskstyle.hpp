#pragma once

#include "todo.hpp"
#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/color.hpp>
#include <string>
using namespace ftxui;
using namespace std;

// How tasks look, which is the same in every panel.

Element statusIcon(TaskStatus status);

Color dateFieldColor(DateField field);
string dateFieldIcon(DateField field);
// the same as above, except for a due date that has passed
string dateLabel(const Todo &todo, DateField field, const Date &today);
Color dateColor(const Todo &todo, DateField field, const Date &today);
string dateIcon(const Todo &todo, DateField field, const Date &today);
