#include "srhd/script/builtins.hpp"

#include "srhd/script/error.hpp"
#include "srhd/script/value.hpp"

#include <cctype>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace srhd::script {
namespace {

bool is_numeric(ValueKind kind) {
  return kind == ValueKind::Int || kind == ValueKind::Dword ||
         kind == ValueKind::Float;
}

Value clone_value(const Value& value);

std::shared_ptr<ArrayData> clone_array(const std::shared_ptr<ArrayData>& source) {
  auto result = std::make_shared<ArrayData>();
  if (!source) {
    return result;
  }
  result->items.reserve(source->items.size());
  for (const Value& item : source->items) {
    result->items.push_back(clone_value(item));
  }
  for (const auto& entry : source->named) {
    result->named.emplace(entry.first, clone_value(entry.second));
  }
  return result;
}

Value clone_value(const Value& value) {
  if (value.kind() == ValueKind::Array) {
    return Value::from_array(clone_array(value.as_array()));
  }
  return value;
}

std::shared_ptr<ArrayData> build_array(const std::vector<int>& dimensions,
                                       std::size_t depth) {
  auto result = std::make_shared<ArrayData>();
  result->items.resize(static_cast<std::size_t>(dimensions[depth]));
  for (Value& item : result->items) {
    if (depth + 1 < dimensions.size()) {
      item = Value::from_array(build_array(dimensions, depth + 1));
    } else {
      item = Value::from_int(0);
    }
  }
  return result;
}

void builtin_newarray(BuiltinArgumentList& av) {
  const bool has_target = av.size() >= 3 && av[1].kind() == ValueKind::Array;
  const std::size_t first_dimension = has_target ? 2 : 1;
  std::vector<int> dimensions;
  for (std::size_t i = first_dimension; i < av.size(); ++i) {
    const int dimension = av[i].as_int();
    if (dimension < 1) {
      throw ScriptError("Invalid array size");
    }
    dimensions.push_back(dimension);
  }
  std::shared_ptr<ArrayData> data;
  if (dimensions.empty()) {
    data = std::make_shared<ArrayData>();
  } else {
    data = build_array(dimensions, 0);
  }
  if (has_target) {
    const std::shared_ptr<ArrayData> target = av[1].as_array();
    if (target) {
      *target = *data;
      av[0] = Value::from_array(target);
    } else {
      av[1] = Value::from_array(data);
      av[0] = av[1];
    }
    return;
  }
  av[0] = Value::from_array(std::move(data));
}

void builtin_free(BuiltinArgumentList& av) {
  if (av.size() < 2) {
    return;
  }
  if (av[1].kind() == ValueKind::Array) {
    const std::shared_ptr<ArrayData> data = av[1].as_array();
    if (data) {
      data->clear();
    }
  }
  av[0] = av[1];
}

void builtin_copy(BuiltinArgumentList& av) {
  if (av.size() < 2) {
    return;
  }
  const bool has_target = av.size() >= 3 && av[1].kind() == ValueKind::Array;
  const Value& source = has_target ? av[2] : av[1];
  const Value copied = clone_value(source);
  if (has_target) {
    const std::shared_ptr<ArrayData> target = av[1].as_array();
    const std::shared_ptr<ArrayData> source_data =
        copied.kind() == ValueKind::Array ? copied.as_array() : nullptr;
    if (target && source_data) {
      *target = *source_data;
      av[0] = Value::from_array(target);
      return;
    }
  }
  av[0] = copied;
}

void builtin_min(BuiltinArgumentList& av) {
  if (av.size() < 2) {
    return;
  }
  Value result = av[1];
  for (std::size_t i = 2; i < av.size(); ++i) {
    if (result.kind() == ValueKind::String && is_numeric(av[i].kind())) {
      result = result.converted(av[i].kind());
    } else if (av[i].kind() == ValueKind::Float &&
               (result.kind() == ValueKind::Int ||
                result.kind() == ValueKind::Dword)) {
      result = result.converted(ValueKind::Float);
    }
    if (result.greater_than(av[i])) {
      result = av[i];
    }
  }
  av[0] = std::move(result);
}

void builtin_max(BuiltinArgumentList& av) {
  if (av.size() < 2) {
    return;
  }
  Value result = av[1];
  for (std::size_t i = 2; i < av.size(); ++i) {
    if (result.kind() == ValueKind::String && is_numeric(av[i].kind())) {
      result = result.converted(av[i].kind());
    } else if (av[i].kind() == ValueKind::Float &&
               (result.kind() == ValueKind::Int ||
                result.kind() == ValueKind::Dword)) {
      result = result.converted(ValueKind::Float);
    }
    if (result.less_than(av[i])) {
      result = av[i];
    }
  }
  av[0] = std::move(result);
}

void builtin_abs(BuiltinArgumentList& av) {
  if (av.size() < 2) {
    return;
  }
  if (av[1].kind() == ValueKind::Int) {
    av[0].set_int(std::abs(av[1].as_int()));
  } else {
    av[0].set_float(std::fabs(av[1].as_float()));
  }
}

void builtin_round(BuiltinArgumentList& av) {
  if (av.size() < 2) {
    return;
  }
  const int step = av.size() >= 3 ? av[2].as_int() : 1;
  if (step == 0) {
    throw ScriptError("Division by zero");
  }
  const double value = av[1].kind() == ValueKind::Float
                           ? av[1].as_float()
                           : static_cast<double>(av[1].as_int());
  const double rounded = std::nearbyint(value / static_cast<double>(step));
  av[0].set_int(static_cast<int>(rounded) * step);
}

void builtin_trim(BuiltinArgumentList& av) {
  if (av.size() < 2) {
    return;
  }
  av[0].set_string(trim_script_string(av[1].as_string()));
}

void builtin_substr(BuiltinArgumentList& av) {
  if (av.size() < 3) {
    return;
  }
  const std::string text = av[1].as_string();
  const int start = av[2].as_int();
  if (start < 0 || static_cast<std::size_t>(start) >= text.size()) {
    av[0].set_string(std::string{});
    return;
  }
  int size = av.size() >= 4 ? av[3].as_int()
                            : std::numeric_limits<int>::max();
  if (size < 0) {
    size = 0;
  }
  const std::size_t begin = static_cast<std::size_t>(start);
  const std::size_t remaining = text.size() - begin;
  if (static_cast<std::size_t>(size) > remaining) {
    size = static_cast<int>(remaining);
  }
  av[0].set_string(text.substr(begin, static_cast<std::size_t>(size)));
}

void builtin_lowercase(BuiltinArgumentList& av) {
  if (av.size() < 2) {
    return;
  }
  std::string text = av[1].as_string();
  const int start = av.size() >= 3 ? av[2].as_int() : 0;
  const int count = av.size() >= 4
                        ? av[3].as_int()
                        : static_cast<int>(text.size()) - start;
  if (start < 0 || count < 1 ||
      static_cast<std::size_t>(start + count) > text.size()) {
    av[0].set_string(std::move(text));
    return;
  }
  for (int i = start; i < start + count; ++i) {
    const unsigned char c = static_cast<unsigned char>(text[static_cast<std::size_t>(i)]);
    text[static_cast<std::size_t>(i)] = static_cast<char>(std::tolower(c));
  }
  av[0].set_string(std::move(text));
}

void builtin_uppercase(BuiltinArgumentList& av) {
  if (av.size() < 2) {
    return;
  }
  std::string text = av[1].as_string();
  const int start = av.size() >= 3 ? av[2].as_int() : 0;
  const int count = av.size() >= 4
                        ? av[3].as_int()
                        : static_cast<int>(text.size()) - start;
  if (start < 0 || count < 1 ||
      static_cast<std::size_t>(start + count) > text.size()) {
    av[0].set_string(std::move(text));
    return;
  }
  for (int i = start; i < start + count; ++i) {
    const unsigned char c = static_cast<unsigned char>(text[static_cast<std::size_t>(i)]);
    text[static_cast<std::size_t>(i)] = static_cast<char>(std::toupper(c));
  }
  av[0].set_string(std::move(text));
}

void builtin_sin(BuiltinArgumentList& av) {
  if (av.size() < 2) {
    return;
  }
  av[0].set_float(std::sin(av[1].as_float()));
}

void builtin_cos(BuiltinArgumentList& av) {
  if (av.size() < 2) {
    return;
  }
  av[0].set_float(std::cos(av[1].as_float()));
}

void builtin_sqrt(BuiltinArgumentList& av) {
  if (av.size() < 2) {
    return;
  }
  av[0].set_float(std::sqrt(av[1].as_float()));
}

void builtin_frac(BuiltinArgumentList& av) {
  if (av.size() < 2) {
    return;
  }
  const double value = av[1].as_float();
  av[0].set_float(value - std::trunc(value));
}

void builtin_int(BuiltinArgumentList& av) {
  if (av.size() < 2) {
    return;
  }
  av[0].set_int(static_cast<int>(std::trunc(av[1].as_float())));
}

void builtin_ord(BuiltinArgumentList& av) {
  if (av.size() < 2) {
    return;
  }
  const std::string text = av[1].as_string();
  if (!text.empty()) {
    av[0].set_int(static_cast<unsigned char>(text[0]));
  }
}

void builtin_arctan(BuiltinArgumentList& av) {
  if (av.size() < 2) {
    return;
  }
  av[0].set_float(std::atan(av[1].as_float()));
}

void builtin_exp(BuiltinArgumentList& av) {
  if (av.size() < 2) {
    return;
  }
  av[0].set_float(std::exp(av[1].as_float()));
}

void builtin_ln(BuiltinArgumentList& av) {
  if (av.size() < 2) {
    return;
  }
  av[0].set_float(std::log(av[1].as_float()));
}

void builtin_sqr(BuiltinArgumentList& av) {
  if (av.size() < 2) {
    return;
  }
  if (av[1].kind() == ValueKind::Int) {
    const int value = av[1].as_int();
    av[0].set_int(value * value);
  } else {
    const double value = av[1].as_float();
    av[0].set_float(value * value);
  }
}

void builtin_findsubstr(BuiltinArgumentList& av) {
  if (av.size() < 3) {
    return;
  }
  const std::string text = av[1].as_string();
  const std::string search = av[2].as_string();
  const int start = av.size() >= 4 ? av[3].as_int() : 0;
  if (start < 0 || static_cast<std::size_t>(start) > text.size()) {
    av[0].set_int(-1);
    return;
  }
  const std::size_t begin = static_cast<std::size_t>(start);
  if (text.size() - begin < search.size()) {
    av[0].set_int(-1);
    return;
  }
  if (text.empty() && search.empty()) {
    av[0].set_int(-1);
    return;
  }
  const std::size_t found = text.find(search, begin);
  av[0].set_int(found == std::string::npos ? -1 : static_cast<int>(found));
}

void builtin_count(BuiltinArgumentList& av) {
  if (av.size() < 2) {
    return;
  }
  if (av[1].kind() == ValueKind::String) {
    av[0].set_int(static_cast<int>(av[1].as_string().size()));
  } else if (av[1].kind() == ValueKind::Array) {
    const std::shared_ptr<ArrayData> data = av[1].as_array();
    av[0].set_int(data ? static_cast<int>(data->size()) : 0);
  }
}

} // namespace

void BuiltinRegistry::add(std::string name, BuiltinFunction function) {
  functions_.insert_or_assign(std::move(name), std::move(function));
}

void BuiltinRegistry::add_constant(std::string name, std::int32_t value) {
  constants_.insert_or_assign(std::move(name), value);
}

const BuiltinFunction* BuiltinRegistry::find(std::string_view name) const {
  const auto found = functions_.find(name);
  return found == functions_.end() ? nullptr : &found->second;
}

bool BuiltinRegistry::contains(std::string_view name) const {
  return functions_.find(name) != functions_.end() ||
         constants_.find(name) != constants_.end();
}

const std::int32_t* BuiltinRegistry::constant(std::string_view name) const {
  const auto found = constants_.find(name);
  return found == constants_.end() ? nullptr : &found->second;
}

void register_default_builtins(BuiltinRegistry& registry) {
  registry.add("min", builtin_min);
  registry.add("max", builtin_max);
  registry.add("abs", builtin_abs);
  registry.add("round", builtin_round);
  registry.add("trim", builtin_trim);
  registry.add("substr", builtin_substr);
  registry.add("lowercase", builtin_lowercase);
  registry.add("uppercase", builtin_uppercase);
  registry.add("sin", builtin_sin);
  registry.add("cos", builtin_cos);
  registry.add("sqrt", builtin_sqrt);
  registry.add("frac", builtin_frac);
  registry.add("int", builtin_int);
  registry.add("ord", builtin_ord);
  registry.add("arctan", builtin_arctan);
  registry.add("exp", builtin_exp);
  registry.add("ln", builtin_ln);
  registry.add("sqr", builtin_sqr);
  registry.add("findsubstr", builtin_findsubstr);
  registry.add("newarray", builtin_newarray);
  registry.add("free", builtin_free);
  registry.add("copy", builtin_copy);
  registry.add("count", builtin_count);
}

BuiltinRegistry make_default_builtins() {
  BuiltinRegistry registry;
  register_default_builtins(registry);
  return registry;
}

} // namespace srhd::script
