#pragma once
#include <string>
#include <vector>
#include <unordered_map>
#include <variant>
#include <stdexcept>
#include <cctype>
#include <sstream>
#include <cstring>
#include <iomanip>

namespace scsp::json {

struct Value;

using Object = std::unordered_map<std::string, Value>;
using Array  = std::vector<Value>;

struct Value {
  enum class Type { Null, Bool, Number, String, Array, Object };

  Type type = Type::Null;
  std::variant<std::monostate, bool, double, std::string, Array, Object> data;

  Value() : type(Type::Null), data(std::monostate{}) {}
  Value(std::nullptr_t) : Value() {}
  Value(bool b) : type(Type::Bool), data(b) {}
  Value(double n) : type(Type::Number), data(n) {}
  Value(int n) : type(Type::Number), data((double)n) {}
  Value(const char* s) : type(Type::String), data(std::string(s)) {}
  Value(std::string s) : type(Type::String), data(std::move(s)) {}
  Value(Array a) : type(Type::Array), data(std::move(a)) {}
  Value(Object o) : type(Type::Object), data(std::move(o)) {}

  bool is_null()   const { return type == Type::Null; }
  bool is_bool()   const { return type == Type::Bool; }
  bool is_number() const { return type == Type::Number; }
  bool is_string() const { return type == Type::String; }
  bool is_array()  const { return type == Type::Array; }
  bool is_object() const { return type == Type::Object; }

  const Array& as_array() const {
    if(!is_array()) throw std::runtime_error("json: not array");
    return std::get<Array>(data);
  }
  Array& as_array() {
    if(!is_array()) throw std::runtime_error("json: not array");
    return std::get<Array>(data);
  }
  const Object& as_object() const {
    if(!is_object()) throw std::runtime_error("json: not object");
    return std::get<Object>(data);
  }
  Object& as_object() {
    if(!is_object()) throw std::runtime_error("json: not object");
    return std::get<Object>(data);
  }
  const std::string& as_string() const {
    if(!is_string()) throw std::runtime_error("json: not string");
    return std::get<std::string>(data);
  }
  double as_number() const {
    if(!is_number()) throw std::runtime_error("json: not number");
    return std::get<double>(data);
  }
  bool as_bool() const {
    if(!is_bool()) throw std::runtime_error("json: not bool");
    return std::get<bool>(data);
  }

  bool contains(const std::string& key) const {
    if(!is_object()) return false;
    const auto& o = std::get<Object>(data);
    return o.find(key) != o.end();
  }

  const Value& at(const std::string& key) const {
    const auto& o = as_object();
    auto it = o.find(key);
    if(it == o.end()) throw std::runtime_error("json: missing key: " + key);
    return it->second;
  }
  Value& operator[](const std::string& key){
    if(!is_object()){ type = Type::Object; data = Object{}; }
    return std::get<Object>(data)[key];
  }
  const Value& operator[](const std::string& key) const { return at(key); }

  Value& operator[](size_t idx){
    auto& a = as_array();
    if(idx >= a.size()) throw std::runtime_error("json: index out of range");
    return a[idx];
  }
  const Value& operator[](size_t idx) const {
    const auto& a = as_array();
    if(idx >= a.size()) throw std::runtime_error("json: index out of range");
    return a[idx];
  }

  size_t size() const {
    if(is_array()) return std::get<Array>(data).size();
    if(is_object()) return std::get<Object>(data).size();
    return 0;
  }

  std::string value_string(const std::string& key, const std::string& def) const {
    if(!contains(key)) return def;
    const auto& v = at(key);
    return v.is_string() ? v.as_string() : def;
  }
  double value_number(const std::string& key, double def) const {
    if(!contains(key)) return def;
    const auto& v = at(key);
    return v.is_number() ? v.as_number() : def;
  }
  int value_int(const std::string& key, int def) const {
    if(!contains(key)) return def;
    const auto& v = at(key);
    return v.is_number() ? (int)v.as_number() : def;
  }
  bool value_bool(const std::string& key, bool def) const {
    if(!contains(key)) return def;
    const auto& v = at(key);
    return v.is_bool() ? v.as_bool() : def;
  }

  // Serialization
  std::string dump(int indent=0) const {
    std::ostringstream oss;
    dump_to(oss, indent, 0);
    return oss.str();
  }

  static Value parse(const std::string& s){
    struct P {
      const std::string& s;
      size_t i=0;

      void ws(){ while(i<s.size() && std::isspace((unsigned char)s[i])) i++; }
      char peek(){ ws(); return (i<s.size()? s[i] : '\0'); }
      bool eat(char c){ ws(); if(i<s.size() && s[i]==c){ i++; return true; } return false; }

      [[noreturn]] void err(const std::string& m){ throw std::runtime_error("json parse error @"+std::to_string(i)+": "+m); }

      std::string parse_string(){
        if(!eat('\"')) err("expected '\"'");
        std::string out;
        while(i<s.size()){
          char c = s[i++];
          if(c=='\"') break;
          if(c=='\\'){
            if(i>=s.size()) err("bad escape");
            char e = s[i++];
            switch(e){
              case '\"': out.push_back('\"'); break;
              case '\\': out.push_back('\\'); break;
              case '/':  out.push_back('/'); break;
              case 'b':  out.push_back('\b'); break;
              case 'f':  out.push_back('\f'); break;
              case 'n':  out.push_back('\n'); break;
              case 'r':  out.push_back('\r'); break;
              case 't':  out.push_back('\t'); break;
              case 'u':
                // minimal: skip 4 hex and insert '?'
                if(i+4> s.size()) err("bad \\u");
                i += 4;
                out.push_back('?');
                break;
              default: err("unknown escape");
            }
          } else {
            out.push_back(c);
          }
        }
        return out;
      }

      double parse_number(){
        ws();
        size_t start=i;
        if(i<s.size() && (s[i]=='-' || s[i]=='+')) i++;
        while(i<s.size() && std::isdigit((unsigned char)s[i])) i++;
        if(i<s.size() && s[i]=='.'){ i++; while(i<s.size() && std::isdigit((unsigned char)s[i])) i++; }
        if(i<s.size() && (s[i]=='e' || s[i]=='E')){
          i++;
          if(i<s.size() && (s[i]=='-' || s[i]=='+')) i++;
          while(i<s.size() && std::isdigit((unsigned char)s[i])) i++;
        }
        const std::string sub = s.substr(start, i-start);
        try { return std::stod(sub); }
        catch(...) { err("bad number"); }
      }

      Value parse_value(){
        ws();
        char c = peek();
        if(c=='{') return parse_object();
        if(c=='[') return parse_array();
        if(c=='\"') return Value(parse_string());
        if(c=='t'){ expect("true"); return Value(true); }
        if(c=='f'){ expect("false"); return Value(false); }
        if(c=='n'){ expect("null"); return Value(nullptr); }
        if(c=='-' || c=='+' || std::isdigit((unsigned char)c)) return Value(parse_number());
        err("unexpected token");
      }

      void expect(const char* lit){
        ws();
        size_t n = std::strlen(lit);
        if(i+n> s.size() || s.compare(i,n,lit)!=0) err(std::string("expected ")+lit);
        i += n;
      }

      Value parse_array(){
        eat('[');
        Array a;
        ws();
        if(eat(']')) return Value(std::move(a));
        while(true){
          a.push_back(parse_value());
          ws();
          if(eat(']')) break;
          if(!eat(',')) err("expected ','");
        }
        return Value(std::move(a));
      }

      Value parse_object(){
        eat('{');
        Object o;
        ws();
        if(eat('}')) return Value(std::move(o));
        while(true){
          ws();
          std::string key = parse_string();
          if(!eat(':')) err("expected ':'");
          Value val = parse_value();
          o.emplace(std::move(key), std::move(val));
          ws();
          if(eat('}')) break;
          if(!eat(',')) err("expected ','");
        }
        return Value(std::move(o));
      }
    };

    P p{s};
    Value v = p.parse_value();
    p.ws();
    if(p.i != s.size()) throw std::runtime_error("json parse: trailing chars");
    return v;
  }

private:
  void dump_to(std::ostream& os, int indent, int level) const {
    auto ind = [&](int lv){ for(int i=0;i<lv*indent;i++) os << ' '; };

    switch(type){
      case Type::Null: os << "null"; break;
      case Type::Bool: os << (as_bool() ? "true" : "false"); break;
      case Type::Number: {
        double n = as_number();
        os << std::setprecision(15) << n;
      } break;
      case Type::String: {
        os << "\"";
        for(char c: as_string()){
          switch(c){
            case '\"': os << "\\\""; break;
            case '\\': os << "\\\\"; break;
            case '\n': os << "\\n"; break;
            case '\r': os << "\\r"; break;
            case '\t': os << "\\t"; break;
            default: os << c; break;
          }
        }
        os << "\"";
      } break;
      case Type::Array: {
        const auto& a = as_array();
        os << "[";
        if(!a.empty()){
          if(indent>0) os << "\n";
          for(size_t i=0;i<a.size();i++){
            if(indent>0) ind(level+1);
            a[i].dump_to(os, indent, level+1);
            if(i+1<a.size()) os << ",";
            if(indent>0) os << "\n";
          }
          if(indent>0) ind(level);
        }
        os << "]";
      } break;
      case Type::Object: {
        const auto& o = as_object();
        os << "{";
        if(!o.empty()){
          if(indent>0) os << "\n";
          size_t k=0;
          for(const auto& kv : o){
            if(indent>0) ind(level+1);
            Value(kv.first).dump_to(os, indent, level+1);
            os << ":";
            if(indent>0) os << " ";
            kv.second.dump_to(os, indent, level+1);
            if(++k<o.size()) os << ",";
            if(indent>0) os << "\n";
          }
          if(indent>0) ind(level);
        }
        os << "}";
      } break;
    }
  }
};

} // namespace scsp::json
