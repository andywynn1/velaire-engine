#pragma once

#include <cstdint>
#include <functional>
#include <string>

namespace velaire {

// Opens a small window and calls `on_press` for every key that goes down, until it returns
// false or the window closes. Esc closes it too. pressed_ns is when macOS says the key went
// down, on the same clock as now_ns(). Chrome takes its key times from the same place.
// With `wanted` above 0, the window also counts: "12 of 100".
void run_key_window(const std::string& text, int wanted,
                    const std::function<bool(std::int64_t pressed_ns)>& on_press);

}  // namespace velaire
