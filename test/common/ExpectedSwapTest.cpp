// SPDX-License-Identifier: CC0-1.0
#include <experimental/expected.hpp>
#include <gtest/gtest.h>
#include <string>
#include <type_traits>

struct no_throw {
  no_throw(std::string i) : i(i) {}
  std::string i;
};
struct canthrow_move {
  canthrow_move(std::string i) : i(i) {}
  canthrow_move(canthrow_move const &) = default;
  canthrow_move(canthrow_move &&other) noexcept(false) : i(other.i) {}
  canthrow_move &operator=(canthrow_move &&) = default;
  std::string i;
};

template <bool should_throw = false> struct willthrow_move {
  willthrow_move(std::string i) : i(i) {}
  willthrow_move(willthrow_move const &) = default;
  willthrow_move(willthrow_move &&other) : i(other.i) {
    if (should_throw)
      throw 0;
  }
  willthrow_move &operator=(willthrow_move &&) = default;
  std::string i;
};
static_assert(std::is_swappable_v<no_throw>, "");

template <class T1, class T2> void swap_test() {
  std::string s1 = "abcdefghijklmnopqrstuvwxyz";
  std::string s2 = "zyxwvutsrqponmlkjihgfedcba";

  using std::swap;
  {
    cxx20::expected<T1, T2> a{s1};
    cxx20::expected<T1, T2> b{s2};
    swap(a, b);
    EXPECT_EQ(a->i, s2);
    EXPECT_EQ(b->i, s1);
  }

  {
    cxx20::expected<T1, T2> a{s1};
    cxx20::expected<T1, T2> b{cxx20::unexpected<T2>(s2)};
    swap(a, b);
    EXPECT_EQ(a.error().i, s2);
    EXPECT_EQ(b->i, s1);
  }

  {
    cxx20::expected<T1, T2> a{cxx20::unexpected<T2>(s1)};
    cxx20::expected<T1, T2> b{s2};
    swap(a, b);
    EXPECT_EQ(a->i, s2);
    EXPECT_EQ(b.error().i, s1);
  }

  {
    cxx20::expected<T1, T2> a{cxx20::unexpected<T2>(s1)};
    cxx20::expected<T1, T2> b{cxx20::unexpected<T2>(s2)};
    swap(a, b);
    EXPECT_EQ(a.error().i, s2);
    EXPECT_EQ(b.error().i, s1);
  }
}

TEST(ExpectedSwapTest, Swap) {
  swap_test<no_throw, no_throw>();
  swap_test<no_throw, canthrow_move>();
  swap_test<canthrow_move, no_throw>();
  // swap_test<canthrow_move, canthrow_move>();

  std::string s1 = "abcdefghijklmnopqrstuvwxyz";
  std::string s2 = "zyxwvutsrqponmlkjihgfedcbaxxx";
  cxx20::expected<no_throw, willthrow_move<true>> a{s1};
  cxx20::expected<no_throw, willthrow_move<true>> b{cxx20::unexpect, s2};

  EXPECT_ANY_THROW(swap(a, b));

  EXPECT_EQ(a->i, s1);
  EXPECT_EQ(b.error().i, s2);
}

TEST(ExpectedSwapTest, Compile) {
  EXPECT_TRUE((std::is_swappable_v<cxx20::expected<no_throw, no_throw>>));
  EXPECT_TRUE((std::is_swappable_v<cxx20::expected<no_throw, canthrow_move>>));
  EXPECT_TRUE((std::is_swappable_v<cxx20::expected<canthrow_move, no_throw>>));
  EXPECT_FALSE(
      (std::is_swappable_v<cxx20::expected<canthrow_move, canthrow_move>>));
}

TEST(ExpectedSwapTest, MixedStateFlags) {
  cxx20::expected<int, int> Value(42);
  cxx20::expected<int, int> Error(cxx20::unexpect, 7);
  Value.swap(Error);
  EXPECT_FALSE(Value.has_value());
  EXPECT_TRUE(Error.has_value());
  if (!Value.has_value() && Error.has_value()) {
    EXPECT_EQ(Value.error(), 7);
    EXPECT_EQ(*Error, 42);
  }

  cxx20::expected<int, int> OtherError(cxx20::unexpect, 5);
  cxx20::expected<int, int> OtherValue(10);
  swap(OtherError, OtherValue);
  EXPECT_TRUE(OtherError.has_value());
  EXPECT_FALSE(OtherValue.has_value());
  if (OtherError.has_value() && !OtherValue.has_value()) {
    EXPECT_EQ(*OtherError, 10);
    EXPECT_EQ(OtherValue.error(), 5);
  }
}

TEST(ExpectedSwapTest, MixedVoidState) {
  cxx20::expected<void, std::string> Value;
  cxx20::expected<void, std::string> Error(cxx20::unexpect, "error");
  Value.swap(Error);
  ASSERT_FALSE(Value.has_value());
  ASSERT_TRUE(Error.has_value());
  EXPECT_EQ(Value.error(), "error");
  swap(Value, Error);
  ASSERT_TRUE(Value.has_value());
  ASSERT_FALSE(Error.has_value());
  EXPECT_EQ(Error.error(), "error");
}

namespace {
template <int Tag> struct TrackedSwapObject {
  static inline int Live = 0;
  explicit TrackedSwapObject(int V) : Value(V) { ++Live; }
  explicit TrackedSwapObject(TrackedSwapObject &&Other) noexcept
      : Value(Other.Value) {
    ++Live;
    Other.Value = -1;
  }
  TrackedSwapObject &operator=(TrackedSwapObject &&Other) noexcept {
    Value = Other.Value;
    Other.Value = -1;
    return *this;
  }
  ~TrackedSwapObject() { --Live; }
  friend void swap(TrackedSwapObject &Left, TrackedSwapObject &Right) noexcept {
    std::swap(Left.Value, Right.Value);
  }
  int Value;
};
} // namespace

TEST(ExpectedSwapTest, MixedStateLifetimes) {
  using ValueType = TrackedSwapObject<0>;
  using ErrorType = TrackedSwapObject<1>;
  {
    cxx20::expected<ValueType, ErrorType> Value(std::in_place, 42);
    cxx20::expected<ValueType, ErrorType> Error(cxx20::unexpect, 7);
    EXPECT_EQ(ValueType::Live, 1);
    EXPECT_EQ(ErrorType::Live, 1);
    Value.swap(Error);
    ASSERT_FALSE(Value.has_value());
    ASSERT_TRUE(Error.has_value());
    EXPECT_EQ(Value.error().Value, 7);
    EXPECT_EQ(Error->Value, 42);
    EXPECT_EQ(ValueType::Live, 1);
    EXPECT_EQ(ErrorType::Live, 1);
    Value.swap(Error);
    ASSERT_TRUE(Value.has_value());
    ASSERT_FALSE(Error.has_value());
    EXPECT_EQ(Value->Value, 42);
    EXPECT_EQ(Error.error().Value, 7);
    EXPECT_EQ(ValueType::Live, 1);
    EXPECT_EQ(ErrorType::Live, 1);
  }
  EXPECT_EQ(ValueType::Live, 0);
  EXPECT_EQ(ErrorType::Live, 0);
}

TEST(ExpectedSwapTest, MixedStateExceptionRecovery) {
  const std::string First = "value";
  const std::string Second = "error";
  {
    cxx20::expected<willthrow_move<true>, no_throw> Value(std::in_place, First);
    cxx20::expected<willthrow_move<true>, no_throw> Error(cxx20::unexpect,
                                                          Second);
    EXPECT_ANY_THROW(Value.swap(Error));
    ASSERT_TRUE(Value.has_value());
    ASSERT_FALSE(Error.has_value());
    EXPECT_EQ(Value->i, First);
    EXPECT_EQ(Error.error().i, Second);
    EXPECT_ANY_THROW(Error.swap(Value));
    ASSERT_TRUE(Value.has_value());
    ASSERT_FALSE(Error.has_value());
    EXPECT_EQ(Value->i, First);
    EXPECT_EQ(Error.error().i, Second);
  }
  {
    cxx20::expected<no_throw, willthrow_move<true>> Value(std::in_place, First);
    cxx20::expected<no_throw, willthrow_move<true>> Error(cxx20::unexpect,
                                                          Second);
    EXPECT_ANY_THROW(Value.swap(Error));
    ASSERT_TRUE(Value.has_value());
    ASSERT_FALSE(Error.has_value());
    EXPECT_EQ(Value->i, First);
    EXPECT_EQ(Error.error().i, Second);
    EXPECT_ANY_THROW(Error.swap(Value));
    ASSERT_TRUE(Value.has_value());
    ASSERT_FALSE(Error.has_value());
    EXPECT_EQ(Value->i, First);
    EXPECT_EQ(Error.error().i, Second);
  }
}

TEST(ExpectedSwapTest, ExplicitValueMove) {
  using Result = cxx20::expected<TrackedSwapObject<2>, canthrow_move>;
  static_assert(std::is_swappable_v<Result>);
  Result Value(std::in_place, 42);
  Result Error(cxx20::unexpect, std::string("error"));
  Error.swap(Value);
  ASSERT_TRUE(Error.has_value());
  ASSERT_FALSE(Value.has_value());
  EXPECT_EQ(Error->Value, 42);
  EXPECT_EQ(Value.error().i, "error");
}
