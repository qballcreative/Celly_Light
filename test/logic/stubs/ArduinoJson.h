#pragma once
#include "Arduino.h"
struct JsonArray; struct JsonObject; struct JsonArrayConst;
struct JsonVariant { template<class T> JsonVariant& operator=(const T&){return *this;}
 JsonVariant operator[](const char*) const {return {};} JsonVariant operator[](int) const {return {};}
 template<class T> T operator|(T d) const {return d;} const char* operator|(const char* d) const {return d;}
 template<class T> bool is() const {return false;} template<class T> T as() const {return T();}
 template<class T> T to(){return T();} template<class T> T add(){return T();}
 operator const char*() const {return "";} operator bool() const {return false;} };
typedef JsonVariant JsonVariantConst;
struct JsonObject : JsonVariant { using JsonVariant::operator=; };
struct JsonArray : JsonVariant { template<class T> void add(const T&){} template<class T> T add(){return T();} JsonVariant* begin(){return nullptr;} JsonVariant* end(){return nullptr;} };
struct JsonArrayConst { const JsonVariant* begin() const {return nullptr;} const JsonVariant* end() const {return nullptr;} };
template<> inline JsonArrayConst JsonVariant::as<JsonArrayConst>() const {return {};}
struct JsonDocument : JsonVariant { void clear(){} template<class T> void set(const T&){} };
struct DeserializationError { bool e=false; operator bool() const {return e;} const char* c_str() const {return "";} };
namespace DeserializationOption { struct FilterT{}; inline FilterT Filter(JsonDocument&){return {};} }
struct Stream;
inline DeserializationError deserializeJson(JsonDocument&, const String&){return {};}
template<class S,class F> DeserializationError deserializeJson(JsonDocument&, S&, F){return {};}
inline size_t serializeJson(const JsonDocument&, String&){return 0;}
