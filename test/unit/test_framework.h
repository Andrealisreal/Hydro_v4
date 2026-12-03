#pragma once

// Лёгкий собственный фреймворк host-тестов (AGENTS.md §4).
// Без внешних зависимостей: только стандартная библиотека C++11.
//
// Использование:
//   HYDRO_TEST(SuiteName, scenario_expectation) {
//     HYDRO_CHECK_EQ(retryDelayMs(1), 5000);
//   }
//
// HYDRO_TEST объявляет функцию и регистрирует её статическим объектом,
// поэтому test_main.cpp не должен перечислять тесты вручную.

#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

namespace hydro {
namespace test {

using TestFunction = void (*)();

/// @brief Одна зарегистрированная проверка.
struct TestCase {
  const char* suite;
  const char* name;
  TestFunction function;
};

/// @brief Реестр тестов, заполняется до входа в main().
inline std::vector<TestCase>& registry() {
  static std::vector<TestCase> cases;
  return cases;
}

/// @brief Счётчик неудачных утверждений за весь прогон.
inline int& failureCount() {
  static int count = 0;
  return count;
}

/// @brief Объект, регистрирующий тест в конструкторе.
struct Registrar {
  Registrar(const char* suite, const char* name, TestFunction function) {
    registry().push_back(TestCase{suite, name, function});
  }
};

/// @brief Зафиксировать неудачное утверждение.
inline void reportFailure(const char* file, int line, const char* expression) {
  std::printf("  [FAIL] %s:%d: %s\n", file, line, expression);
  ++failureCount();
}

/// @brief Зафиксировать неудачное сравнение двух значений.
inline void reportFailureEq(const char* file, int line, const char* expression, long long actual,
                            long long expected) {
  std::printf("  [FAIL] %s:%d: %s (actual=%lld, expected=%lld)\n", file, line, expression, actual,
              expected);
  ++failureCount();
}

/// @brief Зафиксировать несовпадение строк.
inline void reportFailureText(const char* file, int line, const char* expression,
                              const std::string& actual, const std::string& expected) {
  std::printf("  [FAIL] %s:%d: %s (actual=\"%s\", expected=\"%s\")\n", file, line, expression,
              actual.c_str(), expected.c_str());
  ++failureCount();
}

/// @brief Прогнать все зарегистрированные тесты.
/// @return 0, если все проверки прошли; 1 при любом падении.
inline int runAll() {
  std::printf("Running %u test(s)\n", static_cast<unsigned>(registry().size()));

  int failed_tests = 0;
  for (std::size_t i = 0; i < registry().size(); ++i) {
    const TestCase& test = registry()[i];
    const int failures_before = failureCount();
    std::printf("[ RUN  ] %s.%s\n", test.suite, test.name);
    test.function();
    if (failureCount() == failures_before) {
      std::printf("[  OK  ] %s.%s\n", test.suite, test.name);
    } else {
      std::printf("[ FAIL ] %s.%s\n", test.suite, test.name);
      ++failed_tests;
    }
  }

  std::printf("\n%u test(s), %d failed, %d failed check(s)\n",
              static_cast<unsigned>(registry().size()), failed_tests, failureCount());
  return (failed_tests == 0) ? 0 : 1;
}

}  // namespace test
}  // namespace hydro

#define HYDRO_TEST(suite_name, test_name)                                     \
  static void suite_name##_##test_name();                                     \
  static const ::hydro::test::Registrar suite_name##_##test_name##_registrar( \
      #suite_name, #test_name, &suite_name##_##test_name);                    \
  static void suite_name##_##test_name()

#define HYDRO_CHECK(expression)                                      \
  do {                                                               \
    if (!(expression)) {                                             \
      ::hydro::test::reportFailure(__FILE__, __LINE__, #expression); \
      return;                                                        \
    }                                                                \
  } while (false)

#define HYDRO_CHECK_EQ(actual, expected)                                                         \
  do {                                                                                           \
    const long long actual_value = static_cast<long long>(actual);                               \
    const long long expected_value = static_cast<long long>(expected);                           \
    if (actual_value != expected_value) {                                                        \
      ::hydro::test::reportFailureEq(__FILE__, __LINE__, #actual " == " #expected, actual_value, \
                                     expected_value);                                            \
      return;                                                                                    \
    }                                                                                            \
  } while (false)

/// @brief Сравнение строк: HYDRO_CHECK_EQ приводит к целому и для текста не годится.
#define HYDRO_CHECK_STREQ(actual, expected)                                                       \
  do {                                                                                            \
    const std::string actual_text = std::string(actual);                                          \
    const std::string expected_text = std::string(expected);                                      \
    if (actual_text != expected_text) {                                                           \
      ::hydro::test::reportFailureText(__FILE__, __LINE__, #actual " == " #expected, actual_text, \
                                       expected_text);                                            \
      return;                                                                                     \
    }                                                                                             \
  } while (false)
