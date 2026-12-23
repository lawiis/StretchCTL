#include "stretchctl/json.hpp"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace stretchctl {

namespace {

void append_escaped_string(std::string& out, const std::string& s) {
    out.push_back('"');
    for (unsigned char ch : s) {
        switch (ch) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (ch < 0x20) {
                    char buf[7];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(ch));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(ch));
                }
                break;
        }
    }
    out.push_back('"');
}

class Parser {
public:
    explicit Parser(const std::string& text) : src_(text), pos_(0) {}

    JsonValue parse_root() {
        skip_ws();
        JsonValue val = parse_value();
        skip_ws();
        if (pos_ != src_.size()) {
            throw JsonError("Unexpected trailing characters in JSON at offset " + std::to_string(pos_));
        }
        return val;
    }

private:
    const std::string& src_;
    std::size_t pos_;

    void skip_ws() {
        while (pos_ < src_.size()) {
            char c = src_[pos_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++pos_;
            } else {
                break;
            }
        }
    }

    char peek() const {
        if (pos_ >= src_.size()) {
            throw JsonError("Unexpected end of JSON input");
        }
        return src_[pos_];
    }

    char get() {
        char c = peek();
        ++pos_;
        return c;
    }

    JsonValue parse_value() {
        skip_ws();
        char c = peek();
        if (c == 'n') return parse_null();
        if (c == 't' || c == 'f') return parse_bool();
        if (c == '"') return JsonValue(parse_string());
        if (c == '[') return parse_array();
        if (c == '{') return parse_object();
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) return parse_number();
        throw JsonError(std::string("Unexpected character '") + c + "' at offset " + std::to_string(pos_));
    }

    JsonValue parse_null() {
        if (src_.compare(pos_, 4, "null") == 0) {
            pos_ += 4;
            return JsonValue(nullptr);
        }
        throw JsonError("Invalid literal at offset " + std::to_string(pos_));
    }

    JsonValue parse_bool() {
        if (src_.compare(pos_, 4, "true") == 0) {
            pos_ += 4;
            return JsonValue(true);
        }
        if (src_.compare(pos_, 5, "false") == 0) {
            pos_ += 5;
            return JsonValue(false);
        }
        throw JsonError("Invalid boolean literal at offset " + std::to_string(pos_));
    }

    static void append_utf8(std::string& out, std::uint32_t cp) {
        if (cp <= 0x7F) {
            out.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FF) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0xFFFF) {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }

    std::uint32_t parse_hex4() {
        if (pos_ + 4 > src_.size()) {
            throw JsonError("Incomplete unicode escape");
        }
        std::uint32_t val = 0;
        for (int i = 0; i < 4; ++i) {
            char c = src_[pos_++];
            val <<= 4;
            if (c >= '0' && c <= '9') val |= static_cast<std::uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') val |= static_cast<std::uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') val |= static_cast<std::uint32_t>(c - 'A' + 10);
            else throw JsonError("Invalid hex digit in unicode escape");
        }
        return val;
    }

    std::string parse_string() {
        if (get() != '"') {
            throw JsonError("Expected '\"'");
        }
        std::string out;
        while (pos_ < src_.size()) {
            char c = get();
            if (c == '"') {
                return out;
            }
            if (static_cast<unsigned char>(c) < 0x20) {
                throw JsonError("Unescaped control character in JSON string");
            }
            if (c == '\\') {
                char esc = get();
                switch (esc) {
                    case '"':  out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/':  out.push_back('/'); break;
                    case 'b':  out.push_back('\b'); break;
                    case 'f':  out.push_back('\f'); break;
                    case 'n':  out.push_back('\n'); break;
                    case 'r':  out.push_back('\r'); break;
                    case 't':  out.push_back('\t'); break;
                    case 'u': {
                        std::uint32_t cp = parse_hex4();
                        if (cp >= 0xD800 && cp <= 0xDBFF) {
                            if (pos_ + 2 <= src_.size() && src_[pos_] == '\\' && src_[pos_ + 1] == 'u') {
                                pos_ += 2;
                                std::uint32_t low = parse_hex4();
                                if (low >= 0xDC00 && low <= 0xDFFF) {
                                    cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                                }
                            }
                        }
                        append_utf8(out, cp);
                        break;
                    }
                    default:
                        throw JsonError(std::string("Invalid escape sequence \\") + esc);
                }
            } else {
                out.push_back(c);
            }
        }
        throw JsonError("Unterminated JSON string");
    }

    JsonValue parse_number() {
        std::size_t start = pos_;
        if (src_[pos_] == '-') ++pos_;
        if (pos_ >= src_.size() || !std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
            throw JsonError("Invalid JSON number at offset " + std::to_string(start));
        }
        if (src_[pos_] == '0') {
            ++pos_;
        } else {
            while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
                ++pos_;
            }
        }
        bool is_float = false;
        if (pos_ < src_.size() && src_[pos_] == '.') {
            is_float = true;
            ++pos_;
            if (pos_ >= src_.size() || !std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
                throw JsonError("Invalid JSON fractional number");
            }
            while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
                ++pos_;
            }
        }
        if (pos_ < src_.size() && (src_[pos_] == 'e' || src_[pos_] == 'E')) {
            is_float = true;
            ++pos_;
            if (pos_ < src_.size() && (src_[pos_] == '+' || src_[pos_] == '-')) ++pos_;
            if (pos_ >= src_.size() || !std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
                throw JsonError("Invalid JSON exponent");
            }
            while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
                ++pos_;
            }
        }
        std::string token = src_.substr(start, pos_ - start);
        if (!is_float) {
            try {
                std::size_t idx = 0;
                long long val = std::stoll(token, &idx, 10);
                if (idx == token.size()) {
                    return JsonValue(static_cast<std::int64_t>(val));
                }
            } catch (...) {
                // Fall back to double for huge numbers
            }
        }
        char* end_ptr = nullptr;
        double d = std::strtod(token.c_str(), &end_ptr);
        if (end_ptr != token.c_str() + token.size() || !std::isfinite(d)) {
            throw JsonError("Invalid numeric value: " + token);
        }
        return JsonValue(d);
    }

    JsonValue parse_array() {
        get(); // '['
        JsonArray arr;
        skip_ws();
        if (peek() == ']') {
            get();
            return JsonValue(std::move(arr));
        }
        while (true) {
            arr.push_back(parse_value());
            skip_ws();
            char c = get();
            if (c == ']') break;
            if (c != ',') {
                throw JsonError("Expected ',' or ']' in JSON array");
            }
        }
        return JsonValue(std::move(arr));
    }

    JsonValue parse_object() {
        get(); // '{'
        JsonObject obj;
        skip_ws();
        if (peek() == '}') {
            get();
            return JsonValue(std::move(obj));
        }
        while (true) {
            skip_ws();
            std::string key = parse_string();
            skip_ws();
            if (get() != ':') {
                throw JsonError("Expected ':' after JSON object key");
            }
            obj[std::move(key)] = parse_value();
            skip_ws();
            char c = get();
            if (c == '}') break;
            if (c != ',') {
                throw JsonError("Expected ',' or '}' in JSON object");
            }
        }
        return JsonValue(std::move(obj));
    }
};

} // namespace

JsonValue::Type JsonValue::type() const noexcept {
    if (std::holds_alternative<std::nullptr_t>(data_)) return Type::Null;
    if (std::holds_alternative<bool>(data_)) return Type::Bool;
    if (std::holds_alternative<std::int64_t>(data_)) return Type::Int;
    if (std::holds_alternative<double>(data_)) return Type::Double;
    if (std::holds_alternative<std::string>(data_)) return Type::String;
    if (std::holds_alternative<JsonArray>(data_)) return Type::Array;
    return Type::Object;
}

bool JsonValue::as_bool(bool fallback) const noexcept {
    if (auto* p = std::get_if<bool>(&data_)) return *p;
    return fallback;
}

std::int64_t JsonValue::as_int(std::int64_t fallback) const noexcept {
    if (auto* p = std::get_if<std::int64_t>(&data_)) return *p;
    if (auto* d = std::get_if<double>(&data_)) return static_cast<std::int64_t>(*d);
    return fallback;
}

double JsonValue::as_double(double fallback) const noexcept {
    if (auto* d = std::get_if<double>(&data_)) return *d;
    if (auto* i = std::get_if<std::int64_t>(&data_)) return static_cast<double>(*i);
    return fallback;
}

const std::string& JsonValue::as_string() const {
    if (auto* p = std::get_if<std::string>(&data_)) return *p;
    throw JsonError("JSON value is not a string");
}

std::string JsonValue::as_string_or(const std::string& fallback) const {
    if (auto* p = std::get_if<std::string>(&data_)) return *p;
    return fallback;
}

const JsonArray& JsonValue::as_array() const {
    if (auto* p = std::get_if<JsonArray>(&data_)) return *p;
    throw JsonError("JSON value is not an array");
}

const JsonObject& JsonValue::as_object() const {
    if (auto* p = std::get_if<JsonObject>(&data_)) return *p;
    throw JsonError("JSON value is not an object");
}

JsonArray& JsonValue::as_array_mut() {
    if (auto* p = std::get_if<JsonArray>(&data_)) return *p;
    throw JsonError("JSON value is not an array");
}

JsonObject& JsonValue::as_object_mut() {
    if (auto* p = std::get_if<JsonObject>(&data_)) return *p;
    throw JsonError("JSON value is not an object");
}

bool JsonValue::contains(const std::string& key) const noexcept {
    return find(key) != nullptr;
}

const JsonValue* JsonValue::find(const std::string& key) const noexcept {
    if (auto* obj = std::get_if<JsonObject>(&data_)) {
        auto it = obj->find(key);
        if (it != obj->end()) return &it->second;
    }
    return nullptr;
}

std::string JsonValue::dump(int indent) const {
    std::string out;
    dump_impl(out, indent, 0);
    return out;
}

void JsonValue::dump_impl(std::string& out, int indent, int depth) const {
    switch (type()) {
        case Type::Null:
            out += "null";
            break;
        case Type::Bool:
            out += std::get<bool>(data_) ? "true" : "false";
            break;
        case Type::Int:
            out += std::to_string(std::get<std::int64_t>(data_));
            break;
        case Type::Double: {
            std::ostringstream oss;
            oss << std::get<double>(data_);
            out += oss.str();
            break;
        }
        case Type::String:
            append_escaped_string(out, std::get<std::string>(data_));
            break;
        case Type::Array: {
            const auto& arr = std::get<JsonArray>(data_);
            if (arr.empty()) {
                out += "[]";
                break;
            }
            out.push_back('[');
            for (std::size_t i = 0; i < arr.size(); ++i) {
                if (i > 0) out.push_back(',');
                if (indent > 0) {
                    out.push_back('\n');
                    out.append(static_cast<std::size_t>((depth + 1) * indent), ' ');
                }
                arr[i].dump_impl(out, indent, depth + 1);
            }
            if (indent > 0) {
                out.push_back('\n');
                out.append(static_cast<std::size_t>(depth * indent), ' ');
            }
            out.push_back(']');
            break;
        }
        case Type::Object: {
            const auto& obj = std::get<JsonObject>(data_);
            if (obj.empty()) {
                out += "{}";
                break;
            }
            out.push_back('{');
            std::size_t i = 0;
            for (const auto& kv : obj) {
                if (i++ > 0) out.push_back(',');
                if (indent > 0) {
                    out.push_back('\n');
                    out.append(static_cast<std::size_t>((depth + 1) * indent), ' ');
                }
                append_escaped_string(out, kv.first);
                out += (indent > 0 ? ": " : ":");
                kv.second.dump_impl(out, indent, depth + 1);
            }
            if (indent > 0) {
                out.push_back('\n');
                out.append(static_cast<std::size_t>(depth * indent), ' ');
            }
            out.push_back('}');
            break;
        }
    }
}

JsonValue JsonValue::parse(const std::string& text) {
    Parser p(text);
    return p.parse_root();
}

} // namespace stretchctl
