// Build with C++17. Run from the repository root.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include "../src/learn.h"
#include "../src/parent_data.h"
using namespace isle;
struct SaveMock{
  int calls=0,failAt=0,writes=0;
  bool flush(bool force){assert(force);return ++calls!=failAt;}
  void queue(){++writes;}
};
static PackIndex indexData;
static Study student;
int main(){
  static_assert(FamilyData::PageSize==5);
  static_assert(TotalBooks==4);
  unsigned goals[4]={4,4,4,4};
  const char *bad[]={"","5,0,0","5,0,0,","0,0,5,5","20,5,5,21","15,1,0,0","55,5,0,0",
    "20,5,5,05","-5,0,0,0","10,5,0,0,","10,,5,0","5,0,5,0x","20, 5,5,5"};
  for(auto s:bad)assert(!FamilyData::goals(s,goals)&&goals[0]==4);
  assert(!FamilyData::goals("5,0,0,0",goals,0));
  assert(FamilyData::goals("20,20,20,20",goals,30));
  assert(FamilyData::goals("5,0,20,15",goals));
  for(int failed=1;failed<=2;failed++){
    SaveMock disk{0,failed};
    assert(!FamilyData::saveGoals(student,disk,goals));
    assert(student.goal(0)==10 && student.goal(1)==10 && student.goal(2)==10 && student.goal(3)==5);
  }
  SaveMock disk;
  assert(FamilyData::saveGoals(student,disk,goals) && disk.writes==1);
  assert(FamilyData::saveGoals(student,disk,goals) && disk.writes==1);
  for(int k=0;k<4;k++)assert(student.goal(k)==goals[k]);
  char json[10240];
  for(int b=0;b<TotalBooks;b++){
    char path[64];snprintf(path,sizeof path,"books/%s.wib",BookIds[b]);
    auto *file=fopen(path,"rb");assert(file);
    fseek(file,0,SEEK_END);size_t n=ftell(file);rewind(file);
    auto *raw=(uint8_t*)malloc(n);assert(raw&&fread(raw,1,n,file)==n);fclose(file);
    assert(indexData.parse(raw,n,b));active=indexData.view;
    assert(active.count==12 && active.lessons==2 && active.lengths[0]==6 && active.lengths[1]==6);
    assert(FamilyData::goals("5,0,0,0",goals,active.count));
    assert(FamilyData::goals("10,5,5,5",goals,active.count));
    assert(FamilyData::goals("12,0,20,5",goals,active.count));
    const char *invalidShort[]={"11,0,0,0","13,0,0,0","15,0,0,0","20,0,0,0","12,12,0,5","12,5,12,5","12,5,0,12"};
    for(auto invalid:invalidShort){
      assert(!FamilyData::goals(invalid,goals,active.count));
      assert(goals[0]==12 && goals[1]==0 && goals[2]==20 && goals[3]==5);
    }
    student=Study{};student.today=9700;student.rollDay();
    assert(FamilyData::saveGoals(student,disk,goals));
    assert((FamilyData{json,sizeof json}.mistakes(student,0)) && !strcmp(json,"[0,0,[]]"));
    for(int i=0;i<active.count;i++){
      // Include nonsequential ranks and ties, split across both retry flags.
      auto &w=student.stats.words[i];w.errors=1+((i*7)%active.count)/2;
      w.meaning=w.errors/2;w.spelling=w.errors-w.meaning;w.clean=i%3;
      if(i%2)w.retry=1;else student.p.rec[i].retry=true;
      strcpy(w.last,"a\"\\\nb");
    }
    assert(!(FamilyData{json,sizeof json}.mistakes(student,1)));
    assert(!(FamilyData{json,sizeof json}.mistakes(student,-5)));
    assert(!(FamilyData{json,sizeof json}.mistakes(student,15)));
    assert(!(FamilyData{json,20}.mistakes(student,0)));
    for(int j=0;j<active.count;j+=5){
      assert((FamilyData{json,sizeof json}.mistakes(student,j)));
      assert(strstr(json,"a\\u0022\\u005c\\u000ab")!=nullptr);
      printf("PAGE %s\n",json);
    }
    for(int i=0;i<7;i++){
      auto day=student.today-i;auto &d=student.stats.calendar[day%35];d.date=day;
      d.fresh=i;d.drill=2*i;d.review=3*i;d.seconds=60*i;d.fixed=i+1;d.ok=i;d.answers=14;
    }
    student.stats.calendar[(student.today-1)%35].date-=35;
    assert(!(FamilyData{json,32}.report(student,420000,595,10,true)));
    assert((FamilyData{json,900}.report(student,420000,595,10,true)));
    printf("WEEK %s\n",json);free(raw);
  }
}
