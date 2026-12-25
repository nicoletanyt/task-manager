#include "notification.hpp"
#include "shared.hpp"
#include "widgets.hpp"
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
    Element box = panel(isError ? "✗ error" : "✓ success", "",
                        text(" " + _notification.message + " "),
                        isError ? theme::ERROR : theme::SUCCESS) |
                  clear_under;

    // bottom right corner, where it is the least likely to cover a todo
    return vbox({filler(), hbox({filler(), box})});
}

Component CreateNotificationView(AppState &state) {
    return Make<NotificationView>(state.notification);
}
