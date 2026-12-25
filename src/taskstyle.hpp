#pragma once

#include "todo.hpp"
#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/color.hpp>
#include <string>

// How tasks look, which is the same in every panel.

ftxui::Element statusIcon(TaskStatus status);

ftxui::Color dateFieldColor(DateField field);
std::string dateFieldIcon(DateField field);
// the same as above, except for a due date that has passed
std::string dateLabel(const Todo &todo, DateField field, const Date &today);
ftxui::Color dateColor(const Todo &todo, DateField field, const Date &today);
std::string dateIcon(const Todo &todo, DateField field, const Date &today);
