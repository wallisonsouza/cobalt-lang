#pragma once
#include "parser.hpp"

namespace cobalt {
using Fields = std::unordered_map<std::string,Value>;
struct Object { std::string typeName; std::string variantName; std::vector<Value> payload; Fields fields; };
std::string typeOf(const Value& v) {
    if (std::holds_alternative<int64_t>(v)) return "i64";
    if (std::holds_alternative<bool>(v)) return "bool";
    if (std::holds_alternative<std::string>(v)) return "str";
    return std::get<std::shared_ptr<Object>>(v)->typeName;
}
using Scope = std::unordered_map<std::string,std::pair<std::string,bool>>;

struct Cell { Value value; bool mutableValue; };
struct ReturnSignal { Value value; };
struct BreakSignal {};
struct ContinueSignal {};


} // namespace cobalt
