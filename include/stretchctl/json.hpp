#pragma once

#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

namespace stretchctl {

class JsonValue;
using JsonArray = std::vector<JsonValue>;
using JsonObject = std::map<std::string, JsonValue>;

class JsonError : public std::runtime_error {
public:
    explicit JsonError(const std::string& msg) : std::runtime_error(msg) {}
};

class JsonValue {
public:
    enum class Type {
        Null,
        Bool,
        Int,
        Double,
        String,
        Array,
        Object
    };

    JsonValue() : data_(std::nullptr_t{}) {}
    JsonValue(std::nullptr_t) : data_(std::nullptr_t{}) {}
    JsonValue(bool b) : data_(b) {}
    JsonValue(int i) : data_(static_cast<std::int64_t>(i)) {}
    JsonValue(std::int64_t i) : data_(i) {}
    JsonValue(std::uint32_t u) : data_(static_cast<std::int64_t>(u)) {}
    JsonValue(std::uint64_t u) : data_(static_cast<std::int64_t>(u)) {}
    JsonValue(double d) : data_(d) {}
    JsonValue(const char* s) : data_(std::string(s ? s : "")) {}
    JsonValue(std::string s) : data_(std::move(s)) {}
    JsonValue(JsonArray a) : data_(std::move(a)) {}
    JsonValue(JsonObject o) : data_(std::move(o)) {}

    Type type() const noexcept;
    bool is_null() const noexcept { return type() == Type::Null; }
    bool is_bool() const noexcept { return type() == Type::Bool; }
    bool is_int() const noexcept { return type() == Type::Int; }
    bool is_number() const noexcept { return type() == Type::Int || type() == Type::Double; }
    bool is_string() const noexcept { return type() == Type::String; }
    bool is_array() const noexcept { return type() == Type::Array; }
    bool is_object() const noexcept { return type() == Type::Object; }

    bool as_bool(bool fallback = false) const noexcept;
    std::int64_t as_int(std::int64_t fallback = 0) const noexcept;
    double as_double(double fallback = 0.0) const noexcept;
    const std::string& as_string() const;
    std::string as_string_or(const std::string& fallback = "") const;
    const JsonArray& as_array() const;
    const JsonObject& as_object() const;
    JsonArray& as_array_mut();
    JsonObject& as_object_mut();

    bool contains(const std::string& key) const noexcept;
    const JsonValue* find(const std::string& key) const noexcept;

    std::string dump(int indent = 2) const;
    static JsonValue parse(const std::string& text);

private:
    using Variant = std::variant<
        std::nullptr_t,
        bool,
        std::int64_t,
        double,
        std::string,
        JsonArray,
        JsonObject>;

    Variant data_;

    void dump_impl(std::string& out, int indent, int depth) const;
};

} // namespace stretchctl
