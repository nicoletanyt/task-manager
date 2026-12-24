#include "notification.hpp"
#include "shared.hpp"
#include <ftxui/component/animation.hpp>

// errors stay longer, since they usually need to be acted on
const chrono::seconds SUCCESS_DURATION(3);
const chrono::seconds ERROR_DURATION(6);

void Notification::show(NotificationType newType, const string &newMessage) {
    type = newType;
    message = newMessage;
    expiresAt = chrono::steady_clock::now() + (type == NotificationType::Error
                                                   ? ERROR_DURATION
                                                   : SUCCESS_DURATION);
}

void Notification::dismiss() { expiresAt = {}; }

bool Notification::isVisible() const {
    return chrono::steady_clock::now() < expiresAt;
}

Element NotificationView::OnRender() {
    if (!_notification.isVisible())
        return emptyElement();

    // keep redrawing while visible, so that it disappears without any input
    animation::RequestAnimationFrame();

    bool isError = _notification.type == NotificationType::Error;
    Color accent = isError ? Color::Red : Color::Green;
    Element title = hbox({text("┐"),
                          text(isError ? "✗ error" : "✓ success") | bold,
                          text("┌")}) |
                    color(accent);
    Element box = window(title, text(" " + _notification.message + " "),
                         BorderStyle::ROUNDED) |
                  color(accent) | clear_under;

    // top right corner, above the task list
    return vbox({hbox({filler(), box}), filler()});
}

Component CreateNotificationView(AppState &state) {
    return Make<NotificationView>(state.notification);
}
