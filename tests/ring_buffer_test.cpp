#include "velaire/ring_buffer.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <thread>

using velaire::RingBuffer;

// Push and pop, all on one thread.

TEST(RingBuffer, StartsEmpty) {
  RingBuffer<int, 8> ring;
  int out = -1;
  EXPECT_FALSE(ring.pop(out));
  EXPECT_EQ(out, -1);  // an empty pop leaves `out` alone
}

TEST(RingBuffer, FirstInFirstOut) {
  RingBuffer<int, 8> ring;
  EXPECT_TRUE(ring.push(10));
  EXPECT_TRUE(ring.push(20));
  EXPECT_TRUE(ring.push(30));

  int out = 0;
  EXPECT_TRUE(ring.pop(out));
  EXPECT_EQ(out, 10);
  EXPECT_TRUE(ring.pop(out));
  EXPECT_EQ(out, 20);
  EXPECT_TRUE(ring.pop(out));
  EXPECT_EQ(out, 30);
  EXPECT_FALSE(ring.pop(out));
}

TEST(RingBuffer, FullLineRefusesAndKeepsWhatItHas) {
  RingBuffer<int, 4> ring;
  for (int i = 0; i < 4; ++i) EXPECT_TRUE(ring.push(i));  // every slot can be used
  EXPECT_FALSE(ring.push(99));

  int out = -1;
  for (int i = 0; i < 4; ++i) {
    EXPECT_TRUE(ring.pop(out));
    EXPECT_EQ(out, i);
  }
  EXPECT_FALSE(ring.pop(out));  // 99 never got in
}

// Keeps 3 items waiting while 1000 pass through, so the slots get reused many times.
TEST(RingBuffer, WrapsAround) {
  RingBuffer<int, 8> ring;
  int out = -1;
  for (int i = 0; i < 3; ++i) ASSERT_TRUE(ring.push(i));
  for (int i = 3; i < 1'000; ++i) {
    ASSERT_TRUE(ring.push(i));
    ASSERT_TRUE(ring.pop(out));
    ASSERT_EQ(out, i - 3);
  }
}

struct Pair {
  std::int64_t number;
  std::int64_t same_number;  // always equal to number, unless pop reads a half-written slot
};

TEST(RingBufferTwoThreads, NothingIsLostOrMixedUp) {
  constexpr std::int64_t kCount = 100'000;
  RingBuffer<Pair, 8> ring;

  std::thread producer([&] {
    // When the line is full, try again.
    for (std::int64_t i = 0; i < kCount; ++i) {
      while (!ring.push({i, i})) std::this_thread::yield();
    }
  });

  std::int64_t wrong = 0;
  for (std::int64_t i = 0; i < kCount; ++i) {
    Pair out{};
    while (!ring.pop(out)) std::this_thread::yield();
    if (out.number != i || out.same_number != i) ++wrong;
  }

  producer.join();  // wait for the other thread to finish

  EXPECT_EQ(wrong, 0);
  Pair out{};
  EXPECT_FALSE(ring.pop(out));
}
