#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace srhd::script {

enum class ValueKind {
  Empty = 0,
  Int = 1,
  Dword = 2,
  Float = 3,
  String = 4,
  Array = 5,
};

struct ArrayData;

class Value {
public:
  Value() = default;
  explicit Value(ValueKind kind);

  static Value empty();
  static Value from_int(int value);
  static Value from_dword(std::uint32_t value);
  static Value from_float(double value);
  static Value from_string(std::string value);
  static Value from_array(std::shared_ptr<ArrayData> value);
  static Value zero_of(ValueKind kind);

  ValueKind kind() const noexcept { return kind_; }
  bool is_empty() const noexcept { return kind_ == ValueKind::Empty; }
  bool is_array() const noexcept { return kind_ == ValueKind::Array; }

  int as_int() const;
  std::uint32_t as_dword() const;
  double as_float() const;
  std::string as_string() const;
  std::shared_ptr<ArrayData> as_array() const;
  bool truthy() const;

  Value converted(ValueKind target) const;

  void reset(ValueKind kind);
  void set_int(int value);
  void set_dword(std::uint32_t value);
  void set_float(double value);
  void set_string(std::string value);

  void assign_from(const Value& source);

  bool equals(const Value& other) const;
  bool less_than(const Value& other) const;
  bool greater_than(const Value& other) const;

private:
  ValueKind kind_ = ValueKind::Empty;
  int int_value_ = 0;
  std::uint32_t dword_value_ = 0;
  double float_value_ = 0.0;
  std::string string_value_;
  std::shared_ptr<ArrayData> array_value_;
};

struct ArrayData {
  std::vector<Value> items;
  std::map<std::string, Value, std::less<>> named;

  std::size_t size() const noexcept { return items.size() + named.size(); }
  void clear() {
    items.clear();
    named.clear();
  }
};

std::string format_float(double value);
int script_string_to_int(const std::string& text);
double script_string_to_float(const std::string& text);
std::string trim_script_string(const std::string& text);

} // namespace srhd::script
