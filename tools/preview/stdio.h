#pragma once
#include <stdarg.h>
#include <stddef.h>
// Only the conversions used by ui.h. Unknown flags must fail loudly.
inline int snprintf(char *dst, size_t size, const char *format, ...) {
  va_list args;
  va_start(args, format);
  size_t n=0;
  auto emit=[&](char ch) { if (n+1<size) dst[n]=ch; ++n; };
  while (*format) {
    if (*format!='%') {emit(*format++); continue;}
    ++format;
    if (*format=='%') {emit('%'); ++format; continue;}
    if (*format=='s') {
      auto p=va_arg(args,const char*);
      while (*p) emit(*p++);
      ++format; continue;
    }
    int width=0;
    while (*format>='0' && *format<='9') width=10*width+*format++-'0';
    if(*format++!='d') __builtin_trap();
    int number=va_arg(args,int);
    if(number<0) {emit('-'); --width;}
    unsigned a=number<0?0u-unsigned(number):unsigned(number);
    char buf[12];int i=0;
    do {buf[i++]=char('0'+a%10);a/=10;} while(a);
    while(width-->i) emit('0');
    while(i) emit(buf[--i]);
  }
  if(size) dst[n<size?n:size-1]=0;
  va_end(args);
  return int(n);
}
