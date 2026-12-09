#include "srhd/script/value.hpp"

#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>

namespace srhd::script {
namespace {

std::uint32_t bits_of_int(int value) {
  return static_cast<std::uint32_t>(value);
}

int int_of_bits(std::uint32_t value) {
  return static_cast<int>(value);
}

std::string uint_to_decimal(std::uint32_t value) {
  return std::to_string(static_cast<unsigned long long>(value));
}

} // namespace

Value::Value(ValueKind kind) : kind_(kind) {}

Value Value::empty() { return Value{}; }

Value Value::from_int(int value) {
  Value result(ValueKind::Int);
  result.int_value_ = value;
  return result;
}

Value Value::from_dword(std::uint32_t value) {
  Value result(ValueKind::Dword);
  result.dword_value_ = value;
  return result;
}

Value Value::from_float(double value) {
  Value result(ValueKind::Float);
  result.float_value_ = value;
  return result;
}

Value Value::from_string(std::string value) {
  Value result(ValueKind::String);
  result.string_value_ = std::move(value);
  return result;
}

Value Value::from_array(std::shared_ptr<ArrayData> value) {
  Value result(ValueKind::Array);
  result.array_value_ = std::move(value);
  return result;
}

Value Value::zero_of(ValueKind kind) {
  switch (kind) {
  case ValueKind::Empty:
    return Value{};
  case ValueKind::Int:
    return from_int(0);
  case ValueKind::Dword:
    return from_dword(0);
  case ValueKind::Float:
    return from_float(0.0);
  case ValueKind::String:
    return from_string(std::string{});
  case ValueKind::Array:
    return from_array(std::make_shared<ArrayData>());
  }
  return Value{};
}

int Value::as_int() const {
  switch (kind_) {
  case ValueKind::Empty:
    return 0;
  case ValueKind::Int:
    return int_value_;
  case ValueKind::Dword:
    return int_of_bits(dword_value_);
  case ValueKind::Float:
    return static_cast<int>(std::trunc(float_value_));
  case ValueKind::String:
    return script_string_to_int(string_value_);
  case ValueKind::Array:
    return 0;
  }
  return 0;
}

std::uint32_t Value::as_dword() const {
  switch (kind_) {
  case ValueKind::Empty:
    return 0;
  case ValueKind::Int:
    return bits_of_int(int_value_);
  case ValueKind::Dword:
    return dword_value_;
  case ValueKind::Float:
    return static_cast<std::uint32_t>(std::trunc(float_value_));
  case ValueKind::String:
    return static_cast<std::uint32_t>(script_string_to_int(string_value_));
  case ValueKind::Array:
    return 0;
  }
  return 0;
}

double Value::as_float() const {
  switch (kind_) {
  case ValueKind::Empty:
    return 0.0;
  case ValueKind::Int:
    return static_cast<double>(int_value_);
  case ValueKind::Dword:
    return static_cast<double>(dword_value_);
  case ValueKind::Float:
    return float_value_;
  case ValueKind::String:
    return script_string_to_float(string_value_);
  case ValueKind::Array:
    return 0.0;
  }
  return 0.0;
}

std::string Value::as_string() const {
  switch (kind_) {
  case ValueKind::Empty:
    return std::string{};
  case ValueKind::Int:
    return std::to_string(int_value_);
  case ValueKind::Dword:
    return uint_to_decimal(dword_value_);
  case ValueKind::Float:
    return format_float(float_value_);
  case ValueKind::String:
    return string_value_;
  case ValueKind::Array:
    return std::string{};
  }
  return std::string{};
}

bool Value::truthy() const {
  switch (kind_) {
  case ValueKind::Empty:
    return false;
  case ValueKind::Int:
    return int_value_ != 0;
  case ValueKind::Dword:
    return dword_value_ != 0;
  case ValueKind::Float:
    return float_value_ != 0.0;
  case ValueKind::String:
    return !string_value_.empty();
  case ValueKind::Array:
    return array_value_ != nullptr;
  }
  return false;
}

Value Value::converted(ValueKind target) const {
  if (target == ValueKind::Empty) {
    return Value{};
  }
  Value result = zero_of(target);
  result.assign_from(*this);
  return result;
}

void Value::reset(ValueKind kind) {
  kind_ = kind;
  int_value_ = 0;
  dword_value_ = 0;
  float_value_ = 0.0;
  string_value_.clear();
  array_value_.reset();
}

void Value::set_int(int value) {
  switch (kind_) {
  case ValueKind::Empty:
    kind_ = ValueKind::Int;
    int_value_ = value;
    break;
  case ValueKind::Int:
    int_value_ = value;
    break;
  case ValueKind::Dword:
    dword_value_ = bits_of_int(value);
    break;
  case ValueKind::Float:
    float_value_ = static_cast<double>(value);
    break;
  case ValueKind::String:
    string_value_ = std::to_string(value);
    break;
  case ValueKind::Array:
    kind_ = ValueKind::Int;
    array_value_.reset();
    int_value_ = value;
    break;
  }
}

void Value::set_dword(std::uint32_t value) {
  switch (kind_) {
  case ValueKind::Empty:
    kind_ = ValueKind::Dword;
    dword_value_ = value;
    break;
  case ValueKind::Int:
    int_value_ = int_of_bits(value);
    break;
  case ValueKind::Dword:
    dword_value_ = value;
    break;
  case ValueKind::Float:
    float_value_ = static_cast<double>(value);
    break;
  case ValueKind::String:
    string_value_ = uint_to_decimal(value);
    break;
  case ValueKind::Array:
    kind_ = ValueKind::Dword;
    array_value_.reset();
    dword_value_ = value;
    break;
  }
}

void Value::set_float(double value) {
  switch (kind_) {
  case ValueKind::Empty:
    kind_ = ValueKind::Float;
    float_value_ = value;
    break;
  case ValueKind::Int:
    int_value_ = static_cast<int>(std::trunc(value));
    break;
  case ValueKind::Dword:
    dword_value_ = static_cast<std::uint32_t>(std::trunc(value));
    break;
  case ValueKind::Float:
    float_value_ = value;
    break;
  case ValueKind::String:
    string_value_ = format_float(value);
    break;
  case ValueKind::Array:
    kind_ = ValueKind::Float;
    array_value_.reset();
    float_value_ = value;
    break;
  }
}

void Value::set_string(std::string value) {
  switch (kind_) {
  case ValueKind::Empty:
    kind_ = ValueKind::String;
    string_value_ = std::move(value);
    break;
  case ValueKind::Int:
    int_value_ = script_string_to_int(value);
    break;
  case ValueKind::Dword:
    dword_value_ = static_cast<std::uint32_t>(script_string_to_int(value));
    break;
  case ValueKind::Float:
    float_value_ = script_string_to_float(value);
    break;
  case ValueKind::String:
    string_value_ = std::move(value);
    break;
  case ValueKind::Array:
    kind_ = ValueKind::String;
    array_value_.reset();
    string_value_ = std::move(value);
    break;
  }
}

void Value::assign_from(const Value& source) {
  if (kind_ == ValueKind::Empty) {
    switch (source.kind_) {
    case ValueKind::Empty:
      break;
    case ValueKind::Int:
      kind_ = ValueKind::Int;
      int_value_ = source.int_value_;
      break;
    case ValueKind::Dword:
      kind_ = ValueKind::Dword;
      dword_value_ = source.dword_value_;
      break;
    case ValueKind::Float:
      kind_ = ValueKind::Float;
      float_value_ = source.float_value_;
      break;
    case ValueKind::String:
      kind_ = ValueKind::String;
      string_value_ = source.string_value_;
      break;
    case ValueKind::Array:
      kind_ = ValueKind::Array;
      array_value_ = source.array_value_;
      break;
    }
    return;
  }

  switch (kind_) {
  case ValueKind::Empty:
    break;
  case ValueKind::Int:
    int_value_ = source.as_int();
    break;
  case ValueKind::Dword:
    dword_value_ = source.as_dword();
    break;
  case ValueKind::Float:
    float_value_ = source.as_float();
    break;
  case ValueKind::String:
    string_value_ = source.as_string();
    break;
  case ValueKind::Array:
    array_value_ = source.as_array();
    break;
  }
}

std::shared_ptr<ArrayData> Value::as_array() const {
  return kind_ == ValueKind::Array ? array_value_ : nullptr;
}

bool Value::equals(const Value& other) const {
  switch (kind_) {
  case ValueKind::Empty:
    return other.kind_ == ValueKind::Empty;
  case ValueKind::Int:
    return int_value_ == other.as_int();
  case ValueKind::Dword:
    return dword_value_ == other.as_dword();
  case ValueKind::Float:
    return float_value_ == other.as_float();
  case ValueKind::String:
    return string_value_ == other.as_string();
  case ValueKind::Array:
    return array_value_ == other.as_array();
  }
  return false;
}

bool Value::less_than(const Value& other) const {
  switch (kind_) {
  case ValueKind::Empty:
    return false;
  case ValueKind::Int:
    return int_value_ < other.as_int();
  case ValueKind::Dword:
    return dword_value_ < other.as_dword();
  case ValueKind::Float:
    return float_value_ < other.as_float();
  case ValueKind::String:
    return string_value_ < other.as_string();
  case ValueKind::Array:
    return false;
  }
  return false;
}

bool Value::greater_than(const Value& other) const {
  switch (kind_) {
  case ValueKind::Empty:
    return false;
  case ValueKind::Int:
    return int_value_ > other.as_int();
  case ValueKind::Dword:
    return dword_value_ > other.as_dword();
  case ValueKind::Float:
    return float_value_ > other.as_float();
  case ValueKind::String:
    return string_value_ > other.as_string();
  case ValueKind::Array:
    return false;
  }
  return false;
}

std::string format_float(double value) {
  if (std::isnan(value)) {
    return "NAN";
  }
  if (std::isinf(value)) {
    return value < 0 ? "-INF" : "INF";
  }
  std::ostringstream out;
  out << std::setprecision(15) << value;
  return out.str();
}

int script_string_to_int(const std::string& text) {
  std::uint32_t result = 0;
  int sign = 1;
  if (!text.empty() && text[0] == '-') {
    sign = -1;
  }
  for (char c : text) {
    if (c >= '0' && c <= '9') {
      result = result * 10u + static_cast<std::uint32_t>(c - '0');
    }
  }
  return int_of_bits(static_cast<std::uint32_t>(
      sign > 0 ? static_cast<std::int64_t>(result)
               : -static_cast<std::int64_t>(result)));
}

double script_string_to_float(const std::string& text) {
  double value = 0.0;
  std::size_t index = 0;
  for (; index < text.size(); ++index) {
    const char c = text[index];
    if (c >= '0' && c <= '9') {
      value = value * 10.0 + static_cast<double>(c - '0');
    } else if (c == '.') {
      break;
    }
  }
  ++index;
  double divisor = 10.0;
  for (; index < text.size(); ++index) {
    const char c = text[index];
    if (c >= '0' && c <= '9') {
      value += static_cast<double>(c - '0') / divisor;
      divisor *= 10.0;
    }
  }
  for (char c : text) {
    if (c == '-') {
      value = -value;
      break;
    }
  }
  return value;
}

std::string trim_script_string(const std::string& text) {
  std::size_t first = 0;
  const std::size_t count = text.size();
  while (first < count) {
    const unsigned char c = static_cast<unsigned char>(text[first]);
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\0') {
      ++first;
    } else {
      break;
    }
  }
  if (first >= count) {
    return std::string{};
  }
  std::size_t last = count - 1;
  while (last > first) {
    const unsigned char c = static_cast<unsigned char>(text[last]);
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\0') {
      --last;
    } else {
      break;
    }
  }
  return text.substr(first, last - first + 1);
}

} // namespace srhd::script
