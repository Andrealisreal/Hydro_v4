#pragma once

#include <cstdarg>
#include <cstddef>
#include <cstdio>

namespace hydro {
namespace web {
namespace detail {

/// @brief Сборка текста в буфер фиксированного размера.
///
/// @details Ответы веб-сервера формируются в статическом буфере: `String` и
/// динамическая память в обработчике не используются (AGENTS.md §3). Любая
/// перезапись за границу буфера отменяется, а факт переполнения запоминается:
/// вызывающий код возвращает ошибку вместо обрезанного ответа.
class TextBuffer {
public:
  /// @param data Буфер; должен жить дольше объекта.
  /// @param capacity Размер буфера в байтах, включая завершающий нуль.
  TextBuffer(char* data, size_t capacity) noexcept
      : _data(data), _capacity(capacity), _length(0), _ok(capacity > 0) {
    if (_ok) {
      _data[0] = '\0';
    }
  }

  /// @brief Дописать строку.
  /// @return `false`, если строка не поместилась целиком.
  bool append(const char* text) noexcept {
    if (text == nullptr) {
      return _ok;
    }
    for (const char* cursor = text; *cursor != '\0'; ++cursor) {
      if (!put(*cursor)) {
        return false;
      }
    }
    return _ok;
  }

  /// @brief Дописать один символ.
  bool appendChar(char symbol) noexcept { return put(symbol); }

  /// @brief Дописать форматированный текст.
  /// @return `false`, если результат не поместился целиком.
  bool appendf(const char* format, ...) noexcept {
    if (!_ok || _length + 1 >= _capacity) {
      fail();
      return false;
    }
    va_list args;
    va_start(args, format);
    const int written = std::vsnprintf(_data + _length, _capacity - _length, format, args);
    va_end(args);
    if (written < 0) {
      fail();
      return false;
    }
    if (static_cast<size_t>(written) >= _capacity - _length) {
      fail();
      return false;
    }
    _length += static_cast<size_t>(written);
    return true;
  }

  /// @brief Дописать строку как значение JSON: кавычки и управляющие знаки
  /// экранируются, байты UTF-8 передаются как есть.
  bool appendJsonString(const char* value) noexcept {
    if (value == nullptr) {
      return _ok;
    }
    for (const char* cursor = value; *cursor != '\0'; ++cursor) {
      const unsigned char symbol = static_cast<unsigned char>(*cursor);
      if (symbol == '"' || symbol == '\\') {
        if (!put('\\') || !put(static_cast<char>(symbol))) {
          return false;
        }
      } else if (symbol < 0x20) {
        if (!appendf("\\u%04X", static_cast<unsigned>(symbol))) {
          return false;
        }
      } else if (!put(static_cast<char>(symbol))) {
        return false;
      }
    }
    return _ok;
  }

  /// @brief Всё ли дописано без потерь.
  [[nodiscard]] bool ok() const noexcept { return _ok; }

  /// @brief Длина текста без завершающего нуля.
  [[nodiscard]] size_t length() const noexcept { return _length; }

private:
  bool put(char symbol) noexcept {
    if (!_ok) {
      return false;
    }
    if (_length + 1 >= _capacity) {
      fail();
      return false;
    }
    _data[_length++] = symbol;
    _data[_length] = '\0';
    return true;
  }

  void fail() noexcept {
    _ok = false;
    if (_capacity > 0) {
      _data[_capacity - 1] = '\0';
    }
  }

  char* _data;
  size_t _capacity;
  size_t _length;
  bool _ok;
};

}  // namespace detail
}  // namespace web
}  // namespace hydro
