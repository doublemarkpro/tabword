#pragma once
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

// Included after learn.h. Shared between the Tab5 server and host tests.
// Treat every card string and saved spelling as text, never raw JSON or HTML.
struct FamilyData {
  char *dst;
  size_t room;
  bool add(const char *fmt,...){
    if(!room)return false;
    va_list args;va_start(args,fmt);
    int n=vsnprintf(dst,room,fmt,args);
    va_end(args);
    if(n<0||size_t(n)>=room){room=0;return false;}
    dst+=n;room-=n;return true;
  }
  bool quoted(const char *text){
    if(!add("\""))return false;
    for(const unsigned char *p=(const unsigned char*)text;*p;++p){
      if(*p<32||*p=='"'||*p=='\\'){
        if(!add("\\u%04x",unsigned(*p)))return false;
      }else{
        if(room<2){room=0;return false;}
        *dst++=char(*p);--room;
      }
    }
    return add("\"");
  }
  static constexpr int PageSize=5;
  static bool goals(const char *p,unsigned (&out)[4],int count=20){
    if(!p || count<=0)return false;
    const unsigned cap=count<20?unsigned(count):20;
    unsigned v[4];
    for(int i=0;i<4;i++){
      if(*p<'0'||*p>'9')return false;
      unsigned n=*p++-'0';
      if(*p>='0'&&*p<='9'){
        if(!n)return false;
        n=n*10+*p++-'0';
      }
      // A short book can end between two five-word steps, e.g. 5, 10, 12.
      if(i==0 ? (!n || n>cap || (n%5 && n!=cap)) : (n>20 || n%5))return false;
      if(*p!=(i==3?'\0':','))return false;
      if(i!=3)++p;
      v[i]=n;
    }
    memcpy(out,v,sizeof v);return true;
  }
  // One checked SD write for all four goals. A failed write keeps the former
  // plan active and schedules it again in case the readback failed.
  template<class Storage>
  static bool saveGoals(isle::Study &student,Storage &storage,const unsigned (&values)[4]){
    unsigned previous[4];bool changed=false;
    for(int i=0;i<4;i++){
      previous[i]=student.goal(i);
      if(previous[i]!=values[i])changed=true;
    }
    if(!storage.flush(true))return false;
    if(!changed)return true;
    for(int i=0;i<4;i++)student.goal(i)=values[i];
    storage.queue();
    if(storage.flush(true))return true;
    for(int i=0;i<4;i++)student.goal(i)=previous[i];
    storage.queue();return false;
  }
  // Retain the original 0..21 positions. Duration and corrected words are
  // appended to each daily row, and the plan details follow the week.
  bool report(isle::Study &who,unsigned remaining,unsigned used,unsigned limit,bool rtc){
    auto &s=who.stats;
    if(!add("[%d,%d,%d,%d,%d,%d,%d,%d,%d,%u,%u,%u,%u,%d,%u,%d,%d,%u,%u,%d,%d,[",
        who.profile+1,isle::active.id,s.learned,s.target,s.dictated,s.reviewed,
        who.total(true),who.mastered3(),isle::active.count,unsigned(s.correct),
        unsigned(s.total),unsigned(s.spellOK),unsigned(s.spell),s.bestExam,unsigned(s.seconds),
        s.days,s.streak,unsigned(s.stars),remaining,s.dictGoal,s.reviewGoal))return false;
    for(int i=0;i<7 && i<=s.date;i++){
      int day=s.date-i;
      const auto &d=s.calendar[day%35];
      bool valid=d.date==day;
      if(!add("%s[%d,%d,%d,%d,%d,%d,%u,%d]",i?",":"",day,valid?d.fresh:0,
          valid?d.drill:0,valid?d.review:0,valid?d.ok:0,valid?d.answers:0,
          valid?unsigned(d.seconds):0u,valid?d.fixed:0))return false;
    }
    return add("],%d,%d,%d,%d,%u,%u,%d,%d]",who.errorCount(),s.fixed,s.fixGoal,
               s.nExams,used,limit,int(rtc),int(who.today));
  }
  bool mistakes(const isle::Study &who,int offset){
    const int n=who.errorCount();
    if(offset<0||offset>n||offset%PageSize||!add("[%d,%d,[",n,offset))return false;
    for(int j=offset;j<n&&j<offset+PageSize;j++){
      int i=who.rankAt(j);
      if(i<0||i>=isle::active.count)return false;
      const auto &w=who.stats.words[i];
      const auto &c=isle::active.rows[i];
      char unit[96];
      int len=snprintf(unit,sizeof unit,"%s · %s",isle::active.number(c.unit),isle::active.names[c.unit]);
      if(len<0||size_t(len)>=sizeof unit ||
         !add("%s[%d,",j>offset?",":"",i)||!quoted(c.word)||!add(",")||
         !quoted(c.zh)||!add(",")||!quoted(unit)||!add(",%d,%d,%d,",w.errors,w.meaning,w.spelling)||
         !quoted(w.last)||!add(",%d]",w.clean))return false;
    }
    return add("]]");
  }
};
