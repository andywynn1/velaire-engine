#pragma once

// How many times this program has asked for memory with new so far.
// Anything that uses new inside, like a std::vector that grows, counts too.
// Direct calls to malloc do not.
long allocation_count();
