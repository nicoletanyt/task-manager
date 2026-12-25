#pragma once

#include <chrono>
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_base.hpp>
#include <ftxui/dom/elements.hpp>
#include <string>

struct AppState;

enum class NotificationType { Success, Error };

// The latest notification. Call show() from any operation to display a message,
// which replaces the current one and disappears by itself.
struct Notification {
    NotificationType type = NotificationType::Success;
    std::string message = "";
    std::chrono::steady_clock::time_point expiresAt = {};

    void show(NotificationType newType, const std::string &newMessage);
    void dismiss();
    bool isVisible() const;
};

class NotificationView : public ftxui::ComponentBase {
  public:
    NotificationView(const Notification &notification)
        : _notification(notification) {};
    ftxui::Element OnRender() override;

  private:
    const Notification &_notification;
};

ftxui::Component CreateNotificationView(AppState &state);
