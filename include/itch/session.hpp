#pragma once

#include "itch/messages.hpp"

namespace ts {
namespace itch {

// Where we are in the day, from the System Event messages:
//   O start of messages, S start of system hours, Q market open,
//   M market close, E end of system hours, C end of messages
class Session {
public:
    void on_system_event(const SystemEvent& e) {
        last_ = e.event_code;
        if (e.event_code == 'Q') regular_ = true;
        if (e.event_code == 'M') regular_ = false;
    }

    // between Q and M, 9:30 to 16:00
    bool regular_hours() const { return regular_; }
    char last_event() const { return last_; }

private:
    char last_ = 0;
    bool regular_ = false;
};

}  // namespace itch
}  // namespace ts
