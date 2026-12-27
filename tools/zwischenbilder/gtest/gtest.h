// Just enough of GoogleTest's interface to run Aurora's own frame interpolation tests without installing it.
#pragma once
#include <cmath>
#include <cstdio>
#include <functional>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace testing {
class Test {
public:
  virtual ~Test() = default;
  virtual void SetUp() {}
  virtual void TearDown() {}
  virtual void TestBody() = 0;
};
struct Registry {
  std::vector<std::pair<std::string, std::function<Test*()>>> tests;
  int failures = 0;
  static Registry& get() { static Registry r; return r; }
};
struct Report { // prints the failed line and what is streamed into it
  explicit Report(const char* text, const char* file, int line) {
    ++Registry::get().failures;
    std::cout << file << ":" << line << ": failed: " << text;
  }
  ~Report() { std::cout << "\n"; }
  template <class T> Report& operator<<(const T& v) { std::cout << " " << v; return *this; }
};
struct Return { void operator=(const Report&) const {} };
} // namespace testing

#define TEST_CLASS_(base, a, b)                                                                                        \
  struct a##_##b : base { void TestBody() override; };                                                                 \
  static const bool a##_##b##_added = (::testing::Registry::get().tests.emplace_back(#a "." #b, [] { return static_cast<::testing::Test*>(new a##_##b); }), true); \
  void a##_##b::TestBody()
#define TEST_F(fixture, name) TEST_CLASS_(fixture, fixture, name)
#define TEST(suite, name) TEST_CLASS_(::testing::Test, suite, name)

#define EXPECT_(ok, text) if (ok) {} else ::testing::Report(text, __FILE__, __LINE__)
#define ASSERT_(ok, text) if (ok) {} else return ::testing::Return() = ::testing::Report(text, __FILE__, __LINE__)
#define EXPECT_TRUE(a) EXPECT_((a), #a)
#define EXPECT_FALSE(a) EXPECT_(!(a), "not " #a)
#define EXPECT_EQ(a, b) EXPECT_((a) == (b), #a " == " #b)
#define EXPECT_NE(a, b) EXPECT_((a) != (b), #a " != " #b)
#define EXPECT_LT(a, b) EXPECT_((a) < (b), #a " < " #b)
#define EXPECT_LE(a, b) EXPECT_((a) <= (b), #a " <= " #b)
#define EXPECT_GT(a, b) EXPECT_((a) > (b), #a " > " #b)
#define EXPECT_GE(a, b) EXPECT_((a) >= (b), #a " >= " #b)
#define EXPECT_NEAR(a, b, d) EXPECT_(std::abs((a) - (b)) <= (d), #a " near " #b) << (a) << (b)
#define EXPECT_FLOAT_EQ(a, b) EXPECT_NEAR(a, b, 1e-5f)
#define ASSERT_TRUE(a) ASSERT_((a), #a)
#define ASSERT_FALSE(a) ASSERT_(!(a), "not " #a)
#define ASSERT_EQ(a, b) ASSERT_((a) == (b), #a " == " #b)
#define ASSERT_NE(a, b) ASSERT_((a) != (b), #a " != " #b)
#define ASSERT_GT(a, b) ASSERT_((a) > (b), #a " > " #b)
#define ASSERT_GE(a, b) ASSERT_((a) >= (b), #a " >= " #b)

#ifdef GTEST_MAIN_
int main() {
  auto& registry = ::testing::Registry::get();
  int bad = 0;
  for (auto& [name, make] : registry.tests) {
    const int before = registry.failures;
    ::testing::Test* test = make();
    test->SetUp();
    test->TestBody();
    test->TearDown();
    delete test;
    if (registry.failures != before) { ++bad; std::cout << "FAILED " << name << "\n"; }
  }
  std::cout << registry.tests.size() - bad << " of " << registry.tests.size() << " tests passed\n";
  return bad != 0;
}
#endif
