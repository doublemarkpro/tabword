#pragma once
#include <stddef.h>
extern "C" void *memcpy(void *to, const void *from, size_t n);
extern "C" void *memset(void *to, int v, size_t n);
inline size_t strlen(const char *s) {const char *p=s;while(*p) ++p;return p-s;}
inline int strcmp(const char *a,const char *b) {
  while(*a && *a==*b) { ++a; ++b; }
  return (unsigned char)*a-(unsigned char)*b;
}
inline const char *strstr(const char *s, const char *key) {
  if(!*key) return s;
  for(;*s;++s) {
    size_t i=0;
    while(key[i] && s[i]==key[i]) ++i;
    if(!key[i]) return s;
  }
  return nullptr;
}
inline char *strstr(char *s,const char *key) {return const_cast<char*>(strstr((const char*)s,key));}
