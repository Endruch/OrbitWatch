#pragma once
#include <map>
#include <string>
struct Preferences{static inline std::map<std::string,int> kept; int get(const char*k,int d){auto i=kept.find(k);return i==kept.end()?d:i->second;}
 void begin(const char*,bool){} int getUChar(const char*k,int d){return get(k,d);} bool getBool(const char*k,bool d){return get(k,d);} void putUChar(const char*k,int v){kept[k]=v;} void putBool(const char*k,bool v){kept[k]=v;}};
