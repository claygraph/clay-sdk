/**
 * @file clay_ext/json.hpp
 * @brief Standalone zero-dependency C++20 RFC 8259 JSON parser, serializer,
 *        ergonomic DOM builder, and exact-contract JSON Schema helpers.
 */
#pragma once

#include "clay_ext/math.hpp"

#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <initializer_list>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace clay::ext {

class Json {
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

    using ArrayType = std::vector<Json>;
    using ObjectType = std::map<std::string, Json, std::less<>>;

    Json() noexcept : data_(std::monostate{}) {}
    Json(std::nullptr_t) noexcept : data_(std::monostate{}) {}
    Json(bool value) noexcept : data_(value) {}
    Json(int value) noexcept : data_(static_cast<int64_t>(value)) {}
    Json(int64_t value) noexcept : data_(value) {}
    Json(uint32_t value) noexcept : data_(static_cast<int64_t>(value)) {}
    Json(uint64_t value) noexcept {
        if (value <= static_cast<uint64_t>(std::numeric_limits<int64_t>::max())) {
            data_ = static_cast<int64_t>(value);
        } else {
            data_ = static_cast<double>(value);
        }
    }
    Json(float value) noexcept : data_(static_cast<double>(value)) {}
    Json(double value) noexcept : data_(value) {}
    Json(const char* value) {
        if (value) {
            data_ = std::string(value);
        } else {
            data_ = std::monostate{};
        }
    }
    Json(std::string_view value) : data_(std::string(value)) {}
    Json(std::string value) : data_(std::move(value)) {}
    Json(ArrayType value) : data_(std::make_unique<ArrayType>(std::move(value))) {}
    Json(ObjectType value) : data_(std::make_unique<ObjectType>(std::move(value))) {}
    Json(const clay::ext::Vec3& v)
        : data_(std::make_unique<ArrayType>(ArrayType{
              Json(static_cast<double>(v.x)),
              Json(static_cast<double>(v.y)),
              Json(static_cast<double>(v.z))})) {}

    Json(const Json& other) { CopyFrom(other); }
    Json& operator=(const Json& other) {
        if (this != &other) {
            CopyFrom(other);
        }
        return *this;
    }

    Json(Json&& other) noexcept : data_(std::move(other.data_)) {
        other.data_ = std::monostate{};
    }
    Json& operator=(Json&& other) noexcept {
        if (this != &other) {
            data_ = std::move(other.data_);
            other.data_ = std::monostate{};
        }
        return *this;
    }

    ~Json() = default;

    /* ---- Builders ---- */

    static Json Null() noexcept { return Json{}; }

    static Json Object(
        std::initializer_list<std::pair<std::string, Json>> entries = {}) {
        ObjectType obj;
        for (const auto& entry : entries) {
            obj.insert_or_assign(entry.first, entry.second);
        }
        return Json(std::move(obj));
    }

    static Json Array(std::initializer_list<Json> items = {}) {
        ArrayType arr;
        arr.reserve(items.size());
        for (const auto& item : items) {
            arr.push_back(item);
        }
        return Json(std::move(arr));
    }

    static Json FromVec3(clay::ext::Vec3 v) { return Json(v); }

    /* ---- Type Introspection ---- */

    Type GetType() const noexcept {
        switch (data_.index()) {
            case 1: return Type::Bool;
            case 2: return Type::Int;
            case 3: return Type::Double;
            case 4: return Type::String;
            case 5: return Type::Array;
            case 6: return Type::Object;
            case 0:
            default: return Type::Null;
        }
    }

    bool IsNull() const noexcept { return data_.index() == 0; }
    bool IsBool() const noexcept { return data_.index() == 1; }
    bool IsInt() const noexcept { return data_.index() == 2; }
    bool IsDouble() const noexcept { return data_.index() == 3; }
    bool IsNumber() const noexcept { return IsInt() || IsDouble(); }
    bool IsString() const noexcept { return data_.index() == 4; }
    bool IsArray() const noexcept { return data_.index() == 5; }
    bool IsObject() const noexcept { return data_.index() == 6; }

    size_t Size() const noexcept {
        if (const auto* s = std::get_if<std::string>(&data_)) {
            return s->size();
        }
        if (const auto* a = std::get_if<std::unique_ptr<ArrayType>>(&data_)) {
            return *a ? (*a)->size() : 0u;
        }
        if (const auto* o = std::get_if<std::unique_ptr<ObjectType>>(&data_)) {
            return *o ? (*o)->size() : 0u;
        }
        return 0u;
    }

    bool Empty() const noexcept { return IsNull() || Size() == 0u; }

    /* ---- Direct Value Accessors ---- */

    bool AsBool(bool def = false) const noexcept {
        if (const auto* b = std::get_if<bool>(&data_)) {
            return *b;
        }
        return def;
    }

    int64_t AsInt(int64_t def = 0) const noexcept {
        if (const auto* i = std::get_if<int64_t>(&data_)) {
            return *i;
        }
        if (const auto* d = std::get_if<double>(&data_)) {
            if (std::isfinite(*d)) {
                return static_cast<int64_t>(*d);
            }
        }
        return def;
    }

    double AsDouble(double def = 0.0) const noexcept {
        if (const auto* d = std::get_if<double>(&data_)) {
            return *d;
        }
        if (const auto* i = std::get_if<int64_t>(&data_)) {
            return static_cast<double>(*i);
        }
        return def;
    }

    std::string AsString(std::string_view def = {}) const {
        if (const auto* s = std::get_if<std::string>(&data_)) {
            return *s;
        }
        return std::string(def);
    }

    const ArrayType& AsArray() const {
        static const ArrayType kEmpty;
        if (const auto* a = std::get_if<std::unique_ptr<ArrayType>>(&data_)) {
            return *a ? **a : kEmpty;
        }
        return kEmpty;
    }

    const ObjectType& AsObject() const {
        static const ObjectType kEmpty;
        if (const auto* o = std::get_if<std::unique_ptr<ObjectType>>(&data_)) {
            return *o ? **o : kEmpty;
        }
        return kEmpty;
    }

    ArrayType& MutableArray() {
        auto* a = std::get_if<std::unique_ptr<ArrayType>>(&data_);
        if (!a || !*a) {
            data_ = std::make_unique<ArrayType>();
            a = std::get_if<std::unique_ptr<ArrayType>>(&data_);
        }
        return **a;
    }

    ObjectType& MutableObject() {
        auto* o = std::get_if<std::unique_ptr<ObjectType>>(&data_);
        if (!o || !*o) {
            data_ = std::make_unique<ObjectType>();
            o = std::get_if<std::unique_ptr<ObjectType>>(&data_);
        }
        return **o;
    }

    /* ---- Object / Array Indexing & Fluent Builders ---- */

    Json& operator[](std::string_view key) {
        ObjectType& obj = MutableObject();
        const auto it = obj.find(key);
        if (it != obj.end()) {
            return it->second;
        }
        return obj.emplace(std::string(key), Json{}).first->second;
    }

    const Json& operator[](std::string_view key) const noexcept {
        static const Json kNull;
        const Json* found = Get(key);
        return found ? *found : kNull;
    }

    Json& operator[](size_t index) {
        ArrayType& arr = MutableArray();
        if (index >= arr.size()) {
            arr.resize(index + 1u);
        }
        return arr[index];
    }

    const Json& operator[](size_t index) const noexcept {
        static const Json kNull;
        const ArrayType& arr = AsArray();
        return index < arr.size() ? arr[index] : kNull;
    }

    Json& Set(std::string key, Json value) {
        MutableObject().insert_or_assign(std::move(key), std::move(value));
        return *this;
    }

    Json& Push(Json value) {
        MutableArray().push_back(std::move(value));
        return *this;
    }

    bool Has(std::string_view key) const noexcept {
        return Get(key) != nullptr;
    }

    const Json* Get(std::string_view key) const noexcept {
        const auto* o = std::get_if<std::unique_ptr<ObjectType>>(&data_);
        if (!o || !*o) {
            return nullptr;
        }
        const auto it = (*o)->find(key);
        return it != (*o)->end() ? &it->second : nullptr;
    }

    /* ---- Keyed Typed Accessors ---- */

    std::string String(std::string_view key, std::string_view def = {}) const {
        const Json* v = Get(key);
        return (v && v->IsString()) ? v->AsString() : std::string(def);
    }

    bool Bool(std::string_view key, bool def = false) const noexcept {
        const Json* v = Get(key);
        return (v && v->IsBool()) ? v->AsBool() : def;
    }

    int64_t Int(std::string_view key, int64_t def = 0) const noexcept {
        const Json* v = Get(key);
        return (v && v->IsNumber()) ? v->AsInt(def) : def;
    }

    double Double(std::string_view key, double def = 0.0) const noexcept {
        const Json* v = Get(key);
        return (v && v->IsNumber()) ? v->AsDouble(def) : def;
    }

    clay::ext::Vec3 Vec3(std::string_view key,
                         clay::ext::Vec3 def = {}) const noexcept {
        const Json* v = Get(key);
        if (!v) {
            return def;
        }
        if (v->IsArray()) {
            const ArrayType& arr = v->AsArray();
            if (arr.size() >= 3u && arr[0].IsNumber() && arr[1].IsNumber() &&
                arr[2].IsNumber()) {
                return clay::ext::Vec3{
                    static_cast<float>(arr[0].AsDouble()),
                    static_cast<float>(arr[1].AsDouble()),
                    static_cast<float>(arr[2].AsDouble())
                };
            }
        } else if (v->IsObject()) {
            const Json* x = v->Get("x");
            const Json* y = v->Get("y");
            const Json* z = v->Get("z");
            if (x && y && z && x->IsNumber() && y->IsNumber() && z->IsNumber()) {
                return clay::ext::Vec3{
                    static_cast<float>(x->AsDouble()),
                    static_cast<float>(y->AsDouble()),
                    static_cast<float>(z->AsDouble())
                };
            }
        }
        return def;
    }

    std::vector<std::string> StringArray(std::string_view key) const {
        std::vector<std::string> out;
        const Json* v = Get(key);
        if (!v || !v->IsArray()) {
            return out;
        }
        const ArrayType& arr = v->AsArray();
        out.reserve(arr.size());
        for (const Json& item : arr) {
            if (item.IsString()) {
                out.push_back(item.AsString());
            }
        }
        return out;
    }

    std::vector<double> DoubleArray(std::string_view key) const {
        std::vector<double> out;
        const Json* v = Get(key);
        if (!v || !v->IsArray()) {
            return out;
        }
        const ArrayType& arr = v->AsArray();
        out.reserve(arr.size());
        for (const Json& item : arr) {
            if (item.IsNumber()) {
                out.push_back(item.AsDouble());
            }
        }
        return out;
    }

    std::vector<int64_t> IntArray(std::string_view key) const {
        std::vector<int64_t> out;
        const Json* v = Get(key);
        if (!v || !v->IsArray()) {
            return out;
        }
        const ArrayType& arr = v->AsArray();
        out.reserve(arr.size());
        for (const Json& item : arr) {
            if (item.IsNumber()) {
                out.push_back(item.AsInt());
            }
        }
        return out;
    }

    /* ---- Equality ---- */

    friend bool operator==(const Json& a, const Json& b) noexcept {
        if (a.IsNumber() && b.IsNumber()) {
            if (a.IsInt() && b.IsInt()) {
                return std::get<int64_t>(a.data_) == std::get<int64_t>(b.data_);
            }
            return a.AsDouble() == b.AsDouble();
        }
        if (a.data_.index() != b.data_.index()) {
            return false;
        }
        switch (a.GetType()) {
            case Type::Null: return true;
            case Type::Bool: return std::get<bool>(a.data_) == std::get<bool>(b.data_);
            case Type::String: return std::get<std::string>(a.data_) == std::get<std::string>(b.data_);
            case Type::Array: return a.AsArray() == b.AsArray();
            case Type::Object: return a.AsObject() == b.AsObject();
            case Type::Int:
            case Type::Double:
            default: return false;
        }
    }

    friend bool operator!=(const Json& a, const Json& b) noexcept {
        return !(a == b);
    }

    /* ---- Escaping & Serialization (RFC 8259) ---- */

    static std::string EscapeString(std::string_view text) {
        std::string out;
        out.reserve(text.size() + 8u);
        AppendEscaped(out, text);
        return out;
    }

    std::string Dump(int indent = -1) const {
        std::string out;
        DumpTo(out, indent, 0);
        return out;
    }

    std::string Stringify(int indent = -1) const {
        return Dump(indent);
    }

    /* ---- Spec-Compliant RFC 8259 Parser ---- */

    static bool Parse(std::string_view text,
                      Json& out,
                      std::string* outError = nullptr) {
        Parser parser(text);
        Json parsed;
        if (!parser.ParseRoot(parsed)) {
            if (outError) {
                *outError = parser.error;
            }
            return false;
        }
        out = std::move(parsed);
        if (outError) {
            outError->clear();
        }
        return true;
    }

private:
    using Storage = std::variant<
        std::monostate,
        bool,
        int64_t,
        double,
        std::string,
        std::unique_ptr<ArrayType>,
        std::unique_ptr<ObjectType>>;

    void CopyFrom(const Json& other) {
        switch (other.GetType()) {
            case Type::Null:
                data_ = std::monostate{};
                break;
            case Type::Bool:
                data_ = std::get<bool>(other.data_);
                break;
            case Type::Int:
                data_ = std::get<int64_t>(other.data_);
                break;
            case Type::Double:
                data_ = std::get<double>(other.data_);
                break;
            case Type::String:
                data_ = std::get<std::string>(other.data_);
                break;
            case Type::Array:
                data_ = std::make_unique<ArrayType>(other.AsArray());
                break;
            case Type::Object:
                data_ = std::make_unique<ObjectType>(other.AsObject());
                break;
        }
    }

    static void AppendEscaped(std::string& out, std::string_view text) {
        static constexpr char kHex[] = "0123456789abcdef";
        for (unsigned char c : text) {
            switch (c) {
                case '\"': out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\b': out += "\\b"; break;
                case '\f': out += "\\f"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                case '\t': out += "\\t"; break;
                default:
                    if (c < 0x20u) {
                        out += "\\u00";
                        out.push_back(kHex[(c >> 4u) & 0x0Fu]);
                        out.push_back(kHex[c & 0x0Fu]);
                    } else {
                        out.push_back(static_cast<char>(c));
                    }
                    break;
            }
        }
    }

    static void AppendIndent(std::string& out, int indent, int depth) {
        if (indent > 0 && depth > 0) {
            out.append(static_cast<size_t>(indent * depth), ' ');
        }
    }

    static void AppendDouble(std::string& out, double value) {
        if (!std::isfinite(value)) {
            out += "null";
            return;
        }
        if (value == 0.0) {
            out += "0.0";
            return;
        }
        char buf[64]{};
#if defined(__cpp_lib_to_chars) && __cpp_lib_to_chars >= 201611L
        auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf) - 1, value);
        if (ec == std::errc{}) {
            const std::string_view s(buf, static_cast<size_t>(ptr - buf));
            out.append(s);
            if (s.find('.') == std::string_view::npos &&
                s.find('e') == std::string_view::npos &&
                s.find('E') == std::string_view::npos) {
                out += ".0";
            }
            return;
        }
#endif
        const int n = std::snprintf(buf, sizeof(buf), "%.17g", value);
        if (n > 0) {
            const std::string_view s(buf, static_cast<size_t>(n));
            out.append(s);
            if (s.find('.') == std::string_view::npos &&
                s.find('e') == std::string_view::npos &&
                s.find('E') == std::string_view::npos) {
                out += ".0";
            }
        } else {
            out += "0.0";
        }
    }

    void DumpTo(std::string& out, int indent, int depth) const {
        switch (GetType()) {
            case Type::Null:
                out += "null";
                break;
            case Type::Bool:
                out += std::get<bool>(data_) ? "true" : "false";
                break;
            case Type::Int: {
                char buf[32]{};
                auto [ptr, ec] = std::to_chars(
                    buf, buf + sizeof(buf), std::get<int64_t>(data_));
                if (ec == std::errc{}) {
                    out.append(buf, static_cast<size_t>(ptr - buf));
                } else {
                    out += "0";
                }
                break;
            }
            case Type::Double:
                AppendDouble(out, std::get<double>(data_));
                break;
            case Type::String:
                out.push_back('\"');
                AppendEscaped(out, std::get<std::string>(data_));
                out.push_back('\"');
                break;
            case Type::Array: {
                const ArrayType& arr = AsArray();
                if (arr.empty()) {
                    out += "[]";
                    break;
                }
                out.push_back('[');
                for (size_t i = 0; i < arr.size(); ++i) {
                    if (i > 0) {
                        out.push_back(',');
                    }
                    if (indent >= 0) {
                        out.push_back('\n');
                        AppendIndent(out, indent, depth + 1);
                    }
                    arr[i].DumpTo(out, indent, depth + 1);
                }
                if (indent >= 0) {
                    out.push_back('\n');
                    AppendIndent(out, indent, depth);
                }
                out.push_back(']');
                break;
            }
            case Type::Object: {
                const ObjectType& obj = AsObject();
                if (obj.empty()) {
                    out += "{}";
                    break;
                }
                out.push_back('{');
                bool first = true;
                for (const auto& [k, v] : obj) {
                    if (!first) {
                        out.push_back(',');
                    }
                    first = false;
                    if (indent >= 0) {
                        out.push_back('\n');
                        AppendIndent(out, indent, depth + 1);
                    }
                    out.push_back('\"');
                    AppendEscaped(out, k);
                    out += (indent >= 0) ? "\": " : "\":";
                    v.DumpTo(out, indent, depth + 1);
                }
                if (indent >= 0) {
                    out.push_back('\n');
                    AppendIndent(out, indent, depth);
                }
                out.push_back('}');
                break;
            }
        }
    }

    struct Parser {
        static constexpr int kMaxDepth = 256;

        std::string_view text;
        size_t pos = 0;
        size_t line = 1;
        size_t col = 1;
        std::string error;

        explicit Parser(std::string_view input) noexcept : text(input) {}

        bool Eof() const noexcept { return pos >= text.size(); }
        char Peek() const noexcept { return Eof() ? '\0' : text[pos]; }

        char Advance() noexcept {
            const char c = text[pos++];
            if (c == '\n') {
                ++line;
                col = 1;
            } else {
                ++col;
            }
            return c;
        }

        bool Fail(std::string_view msg) {
            error = "Line " + std::to_string(line) + ", col " +
                    std::to_string(col) + ": " + std::string(msg);
            return false;
        }

        void SkipWhitespace() noexcept {
            while (!Eof()) {
                const char c = Peek();
                if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                    Advance();
                } else {
                    break;
                }
            }
        }

        bool ParseRoot(Json& out) {
            SkipWhitespace();
            if (Eof()) {
                return Fail("Empty JSON document.");
            }
            if (!ParseValue(out, 0)) {
                return false;
            }
            SkipWhitespace();
            if (!Eof()) {
                return Fail("Unexpected trailing characters after JSON value.");
            }
            return true;
        }

        bool ParseValue(Json& out, int depth) {
            if (depth > kMaxDepth) {
                return Fail("Maximum JSON nesting depth exceeded.");
            }
            SkipWhitespace();
            if (Eof()) {
                return Fail("Unexpected end of input while expecting a value.");
            }
            const char c = Peek();
            if (c == '{') {
                return ParseObject(out, depth + 1);
            }
            if (c == '[') {
                return ParseArray(out, depth + 1);
            }
            if (c == '\"') {
                std::string s;
                if (!ParseString(s)) {
                    return false;
                }
                out = Json(std::move(s));
                return true;
            }
            if (c == 't') {
                return ParseLiteral("true", Json(true), out);
            }
            if (c == 'f') {
                return ParseLiteral("false", Json(false), out);
            }
            if (c == 'n') {
                return ParseLiteral("null", Json(nullptr), out);
            }
            if (c == '-' || (c >= '0' && c <= '9')) {
                return ParseNumber(out);
            }
            return Fail("Unexpected character while parsing JSON value.");
        }

        bool ParseLiteral(std::string_view lit, Json value, Json& out) {
            if (text.substr(pos, lit.size()) != lit) {
                return Fail("Invalid JSON literal.");
            }
            for (size_t i = 0; i < lit.size(); ++i) {
                Advance();
            }
            out = std::move(value);
            return true;
        }

        static bool ParseHex4(std::string_view s, uint32_t& outCode) noexcept {
            if (s.size() < 4u) {
                return false;
            }
            uint32_t val = 0u;
            for (size_t i = 0; i < 4u; ++i) {
                const char c = s[i];
                uint32_t digit = 0u;
                if (c >= '0' && c <= '9') {
                    digit = static_cast<uint32_t>(c - '0');
                } else if (c >= 'a' && c <= 'f') {
                    digit = static_cast<uint32_t>(c - 'a' + 10);
                } else if (c >= 'A' && c <= 'F') {
                    digit = static_cast<uint32_t>(c - 'A' + 10);
                } else {
                    return false;
                }
                val = (val << 4u) | digit;
            }
            outCode = val;
            return true;
        }

        static void AppendUtf8(std::string& out, uint32_t cp) {
            if (cp <= 0x7Fu) {
                out.push_back(static_cast<char>(cp));
            } else if (cp <= 0x7FFu) {
                out.push_back(static_cast<char>(0xC0u | (cp >> 6u)));
                out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
            } else if (cp <= 0xFFFFu) {
                out.push_back(static_cast<char>(0xE0u | (cp >> 12u)));
                out.push_back(static_cast<char>(0x80u | ((cp >> 6u) & 0x3Fu)));
                out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
            } else {
                out.push_back(static_cast<char>(0xF0u | (cp >> 18u)));
                out.push_back(static_cast<char>(0x80u | ((cp >> 12u) & 0x3Fu)));
                out.push_back(static_cast<char>(0x80u | ((cp >> 6u) & 0x3Fu)));
                out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
            }
        }

        bool ParseString(std::string& out) {
            out.clear();
            if (Peek() != '\"') {
                return Fail("Expected '\"' to start JSON string.");
            }
            Advance();
            while (!Eof()) {
                const unsigned char c = static_cast<unsigned char>(Advance());
                if (c == '\"') {
                    return true;
                }
                if (c < 0x20u) {
                    return Fail("Unescaped control character inside JSON string.");
                }
                if (c != '\\') {
                    out.push_back(static_cast<char>(c));
                    continue;
                }
                if (Eof()) {
                    return Fail("Unterminated escape sequence in JSON string.");
                }
                const char esc = Advance();
                switch (esc) {
                    case '\"': out.push_back('\"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/':  out.push_back('/'); break;
                    case 'b':  out.push_back('\b'); break;
                    case 'f':  out.push_back('\f'); break;
                    case 'n':  out.push_back('\n'); break;
                    case 'r':  out.push_back('\r'); break;
                    case 't':  out.push_back('\t'); break;
                    case 'u': {
                        if (pos + 4u > text.size()) {
                            return Fail("Truncated \\uXXXX unicode escape.");
                        }
                        uint32_t code = 0u;
                        if (!ParseHex4(text.substr(pos, 4u), code)) {
                            return Fail("Invalid hex digits in \\uXXXX escape.");
                        }
                        for (int i = 0; i < 4; ++i) {
                            Advance();
                        }
                        if (code >= 0xD800u && code <= 0xDBFFu) {
                            if (pos + 6u > text.size() || text[pos] != '\\' ||
                                text[pos + 1u] != 'u') {
                                return Fail("Expected low surrogate after high surrogate.");
                            }
                            Advance();
                            Advance();
                            uint32_t low = 0u;
                            if (!ParseHex4(text.substr(pos, 4u), low) ||
                                low < 0xDC00u || low > 0xDFFFu) {
                                return Fail("Invalid UTF-16 low surrogate escape.");
                            }
                            for (int i = 0; i < 4; ++i) {
                                Advance();
                            }
                            const uint32_t cp =
                                0x10000u + ((code - 0xD800u) << 10u) + (low - 0xDC00u);
                            AppendUtf8(out, cp);
                        } else if (code >= 0xDC00u && code <= 0xDFFFu) {
                            return Fail("Unexpected lone UTF-16 low surrogate.");
                        } else {
                            AppendUtf8(out, code);
                        }
                        break;
                    }
                    default:
                        return Fail("Invalid escape sequence in JSON string.");
                }
            }
            return Fail("Unterminated JSON string.");
        }

        bool ParseNumber(Json& out) {
            const size_t start = pos;
            bool isFloat = false;

            if (Peek() == '-') {
                Advance();
            }
            if (Eof()) {
                return Fail("Incomplete JSON number.");
            }
            if (Peek() == '0') {
                Advance();
                if (!Eof() && Peek() >= '0' && Peek() <= '9') {
                    return Fail("Leading zeros are not permitted in JSON numbers.");
                }
            } else if (Peek() >= '1' && Peek() <= '9') {
                while (!Eof() && Peek() >= '0' && Peek() <= '9') {
                    Advance();
                }
            } else {
                return Fail("Invalid JSON number.");
            }

            if (!Eof() && Peek() == '.') {
                isFloat = true;
                Advance();
                if (Eof() || Peek() < '0' || Peek() > '9') {
                    return Fail("Expected digit after decimal point in JSON number.");
                }
                while (!Eof() && Peek() >= '0' && Peek() <= '9') {
                    Advance();
                }
            }

            if (!Eof() && (Peek() == 'e' || Peek() == 'E')) {
                isFloat = true;
                Advance();
                if (!Eof() && (Peek() == '+' || Peek() == '-')) {
                    Advance();
                }
                if (Eof() || Peek() < '0' || Peek() > '9') {
                    return Fail("Expected digit in JSON number exponent.");
                }
                while (!Eof() && Peek() >= '0' && Peek() <= '9') {
                    Advance();
                }
            }

            const std::string_view token = text.substr(start, pos - start);
            if (!isFloat) {
                int64_t intVal = 0;
                auto [ptr, ec] = std::from_chars(
                    token.data(), token.data() + token.size(), intVal);
                if (ec == std::errc{} && ptr == token.data() + token.size()) {
                    out = Json(intVal);
                    return true;
                }
            }

            double dblVal = 0.0;
#if defined(__cpp_lib_to_chars) && __cpp_lib_to_chars >= 201611L
            auto [ptr, ec] = std::from_chars(
                token.data(), token.data() + token.size(), dblVal);
            if (ec != std::errc{} || ptr != token.data() + token.size() ||
                !std::isfinite(dblVal)) {
                return Fail("JSON number is out of representable double range.");
            }
#else
            std::string tmp(token);
            char* endPtr = nullptr;
            dblVal = std::strtod(tmp.c_str(), &endPtr);
            if (endPtr != tmp.c_str() + tmp.size() || !std::isfinite(dblVal)) {
                return Fail("JSON number is out of representable double range.");
            }
#endif
            out = Json(dblVal);
            return true;
        }

        bool ParseArray(Json& out, int depth) {
            Advance(); // '['
            ArrayType arr;
            SkipWhitespace();
            if (!Eof() && Peek() == ']') {
                Advance();
                out = Json(std::move(arr));
                return true;
            }
            while (true) {
                Json element;
                if (!ParseValue(element, depth)) {
                    return false;
                }
                arr.push_back(std::move(element));
                SkipWhitespace();
                if (Eof()) {
                    return Fail("Unterminated JSON array.");
                }
                if (Peek() == ']') {
                    Advance();
                    out = Json(std::move(arr));
                    return true;
                }
                if (Peek() != ',') {
                    return Fail("Expected ',' or ']' in JSON array.");
                }
                Advance();
            }
        }

        bool ParseObject(Json& out, int depth) {
            Advance(); // '{'
            ObjectType obj;
            SkipWhitespace();
            if (!Eof() && Peek() == '}') {
                Advance();
                out = Json(std::move(obj));
                return true;
            }
            while (true) {
                SkipWhitespace();
                if (Eof() || Peek() != '\"') {
                    return Fail("Expected string key in JSON object.");
                }
                std::string key;
                if (!ParseString(key)) {
                    return false;
                }
                SkipWhitespace();
                if (Eof() || Peek() != ':') {
                    return Fail("Expected ':' after JSON object key.");
                }
                Advance();
                Json val;
                if (!ParseValue(val, depth)) {
                    return false;
                }
                obj.insert_or_assign(std::move(key), std::move(val));
                SkipWhitespace();
                if (Eof()) {
                    return Fail("Unterminated JSON object.");
                }
                if (Peek() == '}') {
                    Advance();
                    out = Json(std::move(obj));
                    return true;
                }
                if (Peek() != ',') {
                    return Fail("Expected ',' or '}' in JSON object.");
                }
                Advance();
            }
        }
    };

    Storage data_;
};

/* ========================================================================= */
/* Exact-Contract Command JSON Schema Builders                               */
/* ========================================================================= */

namespace schema {

inline constexpr int64_t kJsonSafeIntMin = -9007199254740991LL;
inline constexpr int64_t kJsonSafeIntMax = 9007199254740991LL;

inline Json Object(
    std::initializer_list<std::pair<std::string, Json>> props = {},
    std::initializer_list<std::string> required = {},
    std::string_view desc = {}) {
    Json obj = Json::Object({
        {"type", "object"},
        {"properties", Json::Object(props)},
        {"additionalProperties", false}
    });
    Json reqArr = Json::Array();
    for (const std::string& name : required) {
        reqArr.Push(name);
    }
    obj.Set("required", std::move(reqArr));
    if (!desc.empty()) {
        obj.Set("description", std::string(desc));
    }
    return obj;
}

inline Json String(std::string_view desc = {},
                   int64_t minLen = -1,
                   int64_t maxLen = -1) {
    Json s = Json::Object({{"type", "string"}});
    if (!desc.empty()) {
        s.Set("description", std::string(desc));
    }
    if (minLen >= 0) {
        s.Set("minLength", minLen);
    }
    if (maxLen >= 0) {
        s.Set("maxLength", maxLen);
    }
    return s;
}

inline Json Enum(std::initializer_list<std::string> values,
                 std::string_view desc = {}) {
    Json s = Json::Object({{"type", "string"}});
    Json arr = Json::Array();
    for (const std::string& v : values) {
        arr.Push(v);
    }
    s.Set("enum", std::move(arr));
    if (!desc.empty()) {
        s.Set("description", std::string(desc));
    }
    return s;
}

inline Json Bool(std::string_view desc = {}) {
    Json s = Json::Object({{"type", "boolean"}});
    if (!desc.empty()) {
        s.Set("description", std::string(desc));
    }
    return s;
}

inline Json Int(int64_t minVal = kJsonSafeIntMin,
                int64_t maxVal = kJsonSafeIntMax,
                std::string_view desc = {}) {
    Json s = Json::Object({
        {"type", "integer"},
        {"minimum", minVal},
        {"maximum", maxVal}
    });
    if (!desc.empty()) {
        s.Set("description", std::string(desc));
    }
    return s;
}

inline Json Number(std::optional<double> minVal = std::nullopt,
                   std::optional<double> maxVal = std::nullopt,
                   std::string_view desc = {}) {
    Json s = Json::Object({{"type", "number"}});
    if (minVal.has_value()) {
        s.Set("minimum", *minVal);
    }
    if (maxVal.has_value()) {
        s.Set("maximum", *maxVal);
    }
    if (!desc.empty()) {
        s.Set("description", std::string(desc));
    }
    return s;
}

inline Json Array(Json itemSchema,
                  std::string_view desc = {},
                  int64_t minItems = -1,
                  int64_t maxItems = -1) {
    Json s = Json::Object({
        {"type", "array"},
        {"items", std::move(itemSchema)}
    });
    if (!desc.empty()) {
        s.Set("description", std::string(desc));
    }
    if (minItems >= 0) {
        s.Set("minItems", minItems);
    }
    if (maxItems >= 0) {
        s.Set("maxItems", maxItems);
    }
    return s;
}

inline Json Vec3(std::string_view desc = {}) {
    return Array(Number(), desc, 3, 3);
}

inline Json PrimPath(std::string_view desc = "Absolute USD prim path.") {
    return String(desc, 1);
}

} // namespace schema

} // namespace clay::ext
