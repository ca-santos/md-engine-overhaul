// nf_json.h: lightweight, zero-dependency recursive-descent JSON parser shared by the plugins (data files: balance tables, configuration). Moved from amphibious-ops/meu_json.h (2026-11-27). No comments in JSON: use keys that start with "_" for notes.
#pragma once
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace nf {
namespace json {

struct Value {
    enum Type { Null, Bool, Number, String, Array, Object };
    Type type = Null;
    bool bval = false;
    double nval = 0.0;
    std::string sval;
    std::vector<Value> arr;
    std::map<std::string, Value> obj;

    bool is_null() const { return type == Null; }
    bool is_bool() const { return type == Bool; }
    bool is_number() const { return type == Number; }
    bool is_string() const { return type == String; }
    bool is_array() const { return type == Array; }
    bool is_object() const { return type == Object; }

    bool as_bool(bool def = false) const { return type == Bool ? bval : def; }
    double as_double(double def = 0.0) const { return type == Number ? nval : def; }
    int as_int(int def = 0) const { return type == Number ? (int)nval : def; }
    std::string as_string(const std::string &def = "") const { return type == String ? sval : def; }

    const Value *get(const std::string &k) const {
        if (type != Object) return nullptr;
        auto it = obj.find(k);
        return it == obj.end() ? nullptr : &it->second;
    }
    bool get_bool(const std::string &k, bool def = false) const {
        const Value *v = get(k);
        return v ? v->as_bool(def) : def;
    }
    double get_double(const std::string &k, double def = 0.0) const {
        const Value *v = get(k);
        return v ? v->as_double(def) : def;
    }
    int get_int(const std::string &k, int def = 0) const {
        const Value *v = get(k);
        return v ? v->as_int(def) : def;
    }
    std::string get_string(const std::string &k, const std::string &def = "") const {
        const Value *v = get(k);
        return v ? v->as_string(def) : def;
    }
};

struct Parser {
    const char *s = nullptr;
    size_t pos = 0;
    size_t len = 0;
    std::string err;

    void skip_ws() {
        while (pos < len) {
            unsigned char c = (unsigned char)s[pos];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') { pos++; continue; }
            if (c == '/' && pos + 1 < len && s[pos + 1] == '/') {
                pos += 2;
                while (pos < len && s[pos] != '\n') pos++;
                continue;
            }
            break;
        }
    }

    bool fail(const std::string &m) {
        if (err.empty()) err = m + " at offset " + std::to_string(pos);
        return false;
    }

    bool parse_string(std::string &out) {
        if (pos >= len || s[pos] != '"') return fail("expected '\"'");
        pos++;
        out.clear();
        while (pos < len) {
            char c = s[pos++];
            if (c == '"') return true;
            if (c == '\\') {
                if (pos >= len) return fail("unterminated escape");
                char e = s[pos++];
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
                        if (pos + 4 > len) return fail("short \\u escape");
                        unsigned cp = 0;
                        for (int i = 0; i < 4; i++) {
                            char h = s[pos++];
                            cp <<= 4;
                            if (h >= '0' && h <= '9') cp |= (unsigned)(h - '0');
                            else if (h >= 'a' && h <= 'f') cp |= (unsigned)(h - 'a' + 10);
                            else if (h >= 'A' && h <= 'F') cp |= (unsigned)(h - 'A' + 10);
                            else return fail("bad hex in \\u");
                        }
                        if (cp < 0x80) out.push_back((char)cp);
                        else if (cp < 0x800) {
                            out.push_back((char)(0xc0 | (cp >> 6)));
                            out.push_back((char)(0x80 | (cp & 0x3f)));
                        } else {
                            out.push_back((char)(0xe0 | (cp >> 12)));
                            out.push_back((char)(0x80 | ((cp >> 6) & 0x3f)));
                            out.push_back((char)(0x80 | (cp & 0x3f)));
                        }
                        break;
                    }
                    default: return fail("unknown escape");
                }
            } else {
                out.push_back(c);
            }
        }
        return fail("unterminated string");
    }

    bool parse_value(Value &out, int depth = 0) {
        if (depth > 64) return fail("max depth exceeded");
        skip_ws();
        if (pos >= len) return fail("unexpected EOF");
        char c = s[pos];
        if (c == '"') {
            out = Value();
            out.type = Value::String;
            return parse_string(out.sval);
        }
        if (c == '{') {
            pos++;
            out = Value();
            out.type = Value::Object;
            skip_ws();
            if (pos < len && s[pos] == '}') { pos++; return true; }
            while (true) {
                skip_ws();
                std::string k;
                if (!parse_string(k)) return false;
                skip_ws();
                if (pos >= len || s[pos] != ':') return fail("expected ':'");
                pos++;
                Value v;
                if (!parse_value(v, depth + 1)) return false;
                out.obj[k] = std::move(v);
                skip_ws();
                if (pos >= len) return fail("unexpected EOF in object");
                if (s[pos] == '}') { pos++; return true; }
                if (s[pos] != ',') return fail("expected ',' or '}'");
                pos++;
            }
        }
        if (c == '[') {
            pos++;
            out = Value();
            out.type = Value::Array;
            skip_ws();
            if (pos < len && s[pos] == ']') { pos++; return true; }
            while (true) {
                Value v;
                if (!parse_value(v, depth + 1)) return false;
                out.arr.push_back(std::move(v));
                skip_ws();
                if (pos >= len) return fail("unexpected EOF in array");
                if (s[pos] == ']') { pos++; return true; }
                if (s[pos] != ',') return fail("expected ',' or ']'");
                pos++;
            }
        }
        if (pos + 4 <= len && memcmp(s + pos, "true", 4) == 0 && (pos + 4 == len || !isalnum((unsigned char)s[pos + 4]))) {
            pos += 4; out = Value(); out.type = Value::Bool; out.bval = true; return true;
        }
        if (pos + 5 <= len && memcmp(s + pos, "false", 5) == 0 && (pos + 5 == len || !isalnum((unsigned char)s[pos + 5]))) {
            pos += 5; out = Value(); out.type = Value::Bool; out.bval = false; return true;
        }
        if (pos + 4 <= len && memcmp(s + pos, "null", 4) == 0 && (pos + 4 == len || !isalnum((unsigned char)s[pos + 4]))) {
            pos += 4; out = Value(); out.type = Value::Null; return true;
        }
        if (c == '-' || isdigit((unsigned char)c)) {
            char *endp = nullptr;
            double v = strtod(s + pos, &endp);
            if (endp == s + pos) return fail("invalid number");
            pos = (size_t)(endp - s);
            out = Value();
            out.type = Value::Number;
            out.nval = v;
            return true;
        }
        return fail(std::string("unexpected character '") + c + "'");
    }
};

inline bool parse(const std::string &text, Value &out, std::string *err_out = nullptr) {
    Parser p;
    p.s = text.c_str();
    p.pos = 0;
    p.len = text.size();
    if (!p.parse_value(out)) {
        if (err_out) *err_out = p.err;
        return false;
    }
    p.skip_ws();
    if (p.pos != p.len) {
        if (err_out) *err_out = "trailing data at offset " + std::to_string(p.pos);
        return false;
    }
    return true;
}

inline bool parse_file(const std::string &path, Value &out, std::string *err_out = nullptr) {
    std::ifstream ifs(path);
    if (!ifs) {
        if (err_out) *err_out = "cannot open file: " + path;
        return false;
    }
    std::ostringstream ss;
    ss << ifs.rdbuf();
    return parse(ss.str(), out, err_out);
}

}  // namespace json
}  // namespace nf
