#include "alloc_counter.hpp"

#include <cstddef>
#include <cstdlib>
#include <new>

namespace {
long count = 0;  ///< Not thread-safe! Only safe for single-threaded tests; do not use in multi-threaded contexts.
}

/// Returns the current number of allocations counted.
long allocation_count() { return count; }

void* operator new(std::size_t size) {
	++count;
	void* memory = std::malloc(size > 0 ? size : 1);
	if (!memory) throw std::bad_alloc();
	return memory;
}

void operator delete(void* memory) noexcept {
	std::free(memory);
}

void operator delete(void* memory, std::size_t) noexcept {
	std::free(memory);
}
