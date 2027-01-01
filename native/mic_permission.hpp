#pragma once

namespace velaire {

// Asks macOS to let us use the microphone, and waits for the answer. Throws if it is no.
void ask_for_microphone();

}  // namespace velaire
