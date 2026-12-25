#pragma once
#include <map>
#include <string>
#include <cstring>
struct Preferences{static inline std::map<std::string,int> kept; int get(const char*k,int d){auto i=kept.find(k);return i==kept.end()?d:i->second;}
 void begin(const char*,bool){} int getUChar(const char*k,int d){return get(k,d);} bool getBool(const char*k,bool d){return get(k,d);} size_t getBytes(const char*k,void*p,size_t n){auto i=bytes.find(k);if(i==bytes.end())return 0;const size_t m=i->second.size()<n?i->second.size():n;memcpy(p,i->second.data(),m);return m;} void putBytes(const char*k,const void*p,size_t n){bytes[k]=std::string((const char*)p,n);} static inline std::map<std::string,std::string> bytes; void putUChar(const char*k,int v){kept[k]=v;} void putBool(const char*k,bool v){kept[k]=v;}};
