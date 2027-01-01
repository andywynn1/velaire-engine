#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

// Runs one input. It has the name that libFuzzer uses, so libFuzzer can run it too.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size);

// Good inputs to start from.
std::vector<std::vector<std::uint8_t>> fuzz_seeds();
