// Minimal UTF-8 JSON value, parser and pretty writer for the converter.
#pragma once
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

struct Json {
    enum Type { Null, Bool, Int, Double, String, Array, Object };
    Type type = Null;
    bool b = false;
    long long i = 0;
    double d = 0.0;
    std::string s;
    std::vector<Json> a;
    std::map<std::string, Json> o;

    Json() = default;
    Json(std::nullptr_t) : type(Null) {}
    Json(bool v) : type(Bool), b(v) {}
    Json(int v) : type(Int), i(v) {}
    Json(long long v) : type(Int), i(v) {}
    Json(double v) : type(Double), d(v) {}
    Json(const char* v) : type(String), s(v) {}
    Json(const std::string& v) : type(String), s(v) {}

    static Json array() { Json j; j.type = Array; return j; }
    static Json object() { Json j; j.type = Object; return j; }

    bool is_null() const { return type == Null; }
    bool is_bool() const { return type == Bool; }
    bool is_int() const { return type == Int; }
    bool is_number() const { return type == Int || type == Double; }
    bool is_string() const { return type == String; }
    bool is_array() const { return type == Array; }
    bool is_object() const { return type == Object; }

    double number(double def = 0.0) const {
        if (type == Double) return d;
        if (type == Int) return static_cast<double>(i);
        return def;
    }
    long long integer(long long def = 0) const {
        if (type == Int) return i;
        if (type == Double) return static_cast<long long>(std::llround(d));
        return def;
    }
    bool boolean(bool def = false) const {
        if (type == Bool) return b;
        if (type == Int) return i != 0;
        return def;
    }
    const std::string& str() const {
        static const std::string empty;
        return type == String ? s : empty;
    }
    bool has(const std::string& k) const {
        return type == Object && o.find(k) != o.end();
    }
    const Json* get(const std::string& k) const {
        if (type != Object) return nullptr;
        auto it = o.find(k);
        return it == o.end() ? nullptr : &it->second;
    }
    Json* get_mut(const std::string& k) {
        if (type != Object) return nullptr;
        auto it = o.find(k);
        return it == o.end() ? nullptr : &it->second;
    }
    Json& set(const std::string& k, Json v) {
        if (type != Object) { type = Object; o.clear(); }
        o[k] = std::move(v);
        return o[k];
    }
    Json& operator[](const std::string& k) { return set(k, Json()); }
    void push(Json v) {
        if (type != Array) { type = Array; a.clear(); }
        a.push_back(std::move(v));
    }
    size_t size() const {
        if (type == Array) return a.size();
        if (type == Object) return o.size();
        if (type == String) return s.size();
        return 0;
    }
};

namespace json_detail {

inline std::string num_double(double v) {
    if (!std::isfinite(v)) return "0.0";
    if (v == 0.0) return std::signbit(v) ? "-0.0" : "0.0";
    char buf[64];
    auto res = std::to_chars(buf, buf + sizeof(buf), v);
    if (res.ec == std::errc()) {
        std::string t(buf, res.ptr);
        if (t.find('.') == std::string::npos && t.find('e') == std::string::npos && t.find('E') == std::string::npos)
            t += ".0";
        return t;
    }
    std::snprintf(buf, sizeof(buf), "%.17g", v);
    std::string t(buf);
    if (t.find('.') == std::string::npos && t.find('e') == std::string::npos) t += ".0";
    return t;
}

inline void escape_string(std::ostringstream& out, const std::string& s) {
    out << '"';
    for (unsigned char c : s) {
        switch (c) {
            case '"': out << "\\\""; break;
            case '\\': out << "\\\\"; break;
            case '\b': out << "\\b"; break;
            case '\f': out << "\\f"; break;
            case '\n': out << "\\n"; break;
            case '\r': out << "\\r"; break;
            case '\t': out << "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out << buf;
                } else {
                    out << static_cast<char>(c);
                }
        }
    }
    out << '"';
}

inline void write_value(std::ostringstream& out, const Json& j, int indent, int depth) {
    switch (j.type) {
        case Json::Null: out << "null"; break;
        case Json::Bool: out << (j.b ? "true" : "false"); break;
        case Json::Int: out << j.i; break;
        case Json::Double: out << num_double(j.d); break;
        case Json::String: escape_string(out, j.s); break;
        case Json::Array: {
            if (j.a.empty()) { out << "[]"; break; }
            out << '[';
            for (size_t k = 0; k < j.a.size(); ++k) {
                if (k) out << ',';
                if (indent >= 0) {
                    out << '\n' << std::string((depth + 1) * indent, ' ');
                }
                write_value(out, j.a[k], indent, depth + 1);
            }
            if (indent >= 0) out << '\n' << std::string(depth * indent, ' ');
            out << ']';
            break;
        }
        case Json::Object: {
            if (j.o.empty()) { out << "{}"; break; }
            out << '{';
            bool first = true;
            for (const auto& kv : j.o) {
                if (!first) out << ',';
                first = false;
                if (indent >= 0) {
                    out << '\n' << std::string((depth + 1) * indent, ' ');
                }
                escape_string(out, kv.first);
                out << (indent >= 0 ? ": " : ":");
                write_value(out, kv.second, indent, depth + 1);
            }
            if (indent >= 0) out << '\n' << std::string(depth * indent, ' ');
            out << '}';
            break;
        }
    }
}

struct Parser {
    const std::string& src;
    size_t pos = 0;
    explicit Parser(const std::string& s) : src(s) {}

    [[noreturn]] void fail(const char* msg) {
        throw std::runtime_error(std::string("JSON parse error at ") + std::to_string(pos) + ": " + msg);
    }
    void skip_ws() {
        while (pos < src.size()) {
            unsigned char c = static_cast<unsigned char>(src[pos]);
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') { ++pos; continue; }
            // tolerate // and /* */ comments in user-edited files
            if (c == '/' && pos + 1 < src.size() && src[pos + 1] == '/') {
                pos += 2;
                while (pos < src.size() && src[pos] != '\n') ++pos;
                continue;
            }
            if (c == '/' && pos + 1 < src.size() && src[pos + 1] == '*') {
                pos += 2;
                while (pos + 1 < src.size() && !(src[pos] == '*' && src[pos + 1] == '/')) ++pos;
                pos = std::min(src.size(), pos + 2);
                continue;
            }
            break;
        }
    }
    static void utf8_append(std::string& out, unsigned cp) {
        if (cp <= 0x7F) out.push_back(static_cast<char>(cp));
        else if (cp <= 0x7FF) {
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
    unsigned hex4() {
        if (pos + 4 > src.size()) fail("bad unicode escape");
        unsigned v = 0;
        for (int k = 0; k < 4; ++k) {
            char c = src[pos++];
            v <<= 4;
            if (c >= '0' && c <= '9') v |= static_cast<unsigned>(c - '0');
            else if (c >= 'a' && c <= 'f') v |= static_cast<unsigned>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= static_cast<unsigned>(c - 'A' + 10);
            else fail("bad hex digit");
        }
        return v;
    }
    std::string parse_string() {
        if (src[pos] != '"') fail("expected string");
        ++pos;
        std::string out;
        while (pos < src.size()) {
            char c = src[pos++];
            if (c == '"') return out;
            if (c != '\\') { out.push_back(c); continue; }
            if (pos >= src.size()) fail("unterminated escape");
            char e = src[pos++];
            switch (e) {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u': {
                    unsigned cp = hex4();
                    if (cp >= 0xD800 && cp <= 0xDBFF && pos + 2 <= src.size() && src[pos] == '\\' && src[pos + 1] == 'u') {
                        pos += 2;
                        unsigned lo = hex4();
                        if (lo >= 0xDC00 && lo <= 0xDFFF) {
                            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        }
                    }
                    utf8_append(out, cp);
                    break;
                }
                default: fail("unknown escape");
            }
        }
        fail("unterminated string");
    }
    Json parse_number() {
        size_t start = pos;
        bool is_float = false;
        if (src[pos] == '-') ++pos;
        while (pos < src.size() && src[pos] >= '0' && src[pos] <= '9') ++pos;
        if (pos < src.size() && src[pos] == '.') {
            is_float = true; ++pos;
            while (pos < src.size() && src[pos] >= '0' && src[pos] <= '9') ++pos;
        }
        if (pos < src.size() && (src[pos] == 'e' || src[pos] == 'E')) {
            is_float = true; ++pos;
            if (pos < src.size() && (src[pos] == '+' || src[pos] == '-')) ++pos;
            while (pos < src.size() && src[pos] >= '0' && src[pos] <= '9') ++pos;
        }
        std::string tok = src.substr(start, pos - start);
        if (!is_float) {
            try {
                size_t used = 0;
                long long v = std::stoll(tok, &used);
                if (used == tok.size()) return Json(v);
            } catch (...) {}
        }
        return Json(std::strtod(tok.c_str(), nullptr));
    }
    Json parse_value() {
        skip_ws();
        if (pos >= src.size()) fail("unexpected end");
        char c = src[pos];
        if (c == '"') return Json(parse_string());
        if (c == '{') {
            ++pos;
            Json obj = Json::object();
            skip_ws();
            if (pos < src.size() && src[pos] == '}') { ++pos; return obj; }
            while (true) {
                skip_ws();
                std::string k = parse_string();
                skip_ws();
                if (pos >= src.size() || src[pos] != ':') fail("expected ':'");
                ++pos;
                obj.o[k] = parse_value();
                skip_ws();
                if (pos >= src.size()) fail("unterminated object");
                if (src[pos] == ',') { ++pos; skip_ws(); if (pos < src.size() && src[pos] == '}') { ++pos; break; } continue; }
                if (src[pos] == '}') { ++pos; break; }
                fail("expected ',' or '}'");
            }
            return obj;
        }
        if (c == '[') {
            ++pos;
            Json arr = Json::array();
            skip_ws();
            if (pos < src.size() && src[pos] == ']') { ++pos; return arr; }
            while (true) {
                arr.a.push_back(parse_value());
                skip_ws();
                if (pos >= src.size()) fail("unterminated array");
                if (src[pos] == ',') { ++pos; skip_ws(); if (pos < src.size() && src[pos] == ']') { ++pos; break; } continue; }
                if (src[pos] == ']') { ++pos; break; }
                fail("expected ',' or ']'");
            }
            return arr;
        }
        if (src.compare(pos, 4, "true") == 0) { pos += 4; return Json(true); }
        if (src.compare(pos, 5, "false") == 0) { pos += 5; return Json(false); }
        if (src.compare(pos, 4, "null") == 0) { pos += 4; return Json(nullptr); }
        if (c == '-' || (c >= '0' && c <= '9')) return parse_number();
        fail("unexpected token");
    }
};

} // namespace json_detail

inline Json json_parse(const std::string& text) {
    std::string src = text;
    if (src.size() >= 3 && static_cast<unsigned char>(src[0]) == 0xEF &&
        static_cast<unsigned char>(src[1]) == 0xBB && static_cast<unsigned char>(src[2]) == 0xBF) {
        src.erase(0, 3);
    }
    json_detail::Parser p(src);
    Json v = p.parse_value();
    p.skip_ws();
    if (p.pos != src.size()) p.fail("trailing characters");
    return v;
}

inline Json json_read_file(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open " + path);
    std::ostringstream ss;
    ss << in.rdbuf();
    return json_parse(ss.str());
}

inline std::string json_dump(const Json& j, int indent = 2) {
    std::ostringstream out;
    json_detail::write_value(out, j, indent, 0);
    return out.str();
}

inline void json_write_file(const Json& j, const std::string& path) {
    std::string tmp = path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary);
        if (!out) throw std::runtime_error("cannot write " + tmp);
        std::string s = json_dump(j, 2);
        s.push_back('\n');
        out.write(s.data(), static_cast<std::streamsize>(s.size()));
    }
    std::remove(path.c_str());
    if (std::rename(tmp.c_str(), path.c_str()) != 0) {
        std::ofstream out(path, std::ios::binary);
        std::ifstream in(tmp, std::ios::binary);
        out << in.rdbuf();
        std::remove(tmp.c_str());
    }
}