  void center(){
    heading("学习中心");
    snprintf(buf,sizeof buf,"%s   ·   学员 %d",Titles[active.id],s.profile+1);
    label(buf,353,54,25,Muted);
    snprintf(buf,sizeof buf,"今日新词  %d / %d     ·     %d 颗星",s.stats.learned,s.stats.target,int(s.stats.stars));
    label(buf,1228,54,25,Green,Heavy,1,525);
    const char *name[]={"今日计划","单词总览","自选听写","错词本","单元考试","学习报告","趣味闯关","我的小岛","家长中心","学习档案"};
    const char *note[]={"设置每日目标","点读与连读","范围和纸笔模式","按错误次数复习","综合测试与重做","趋势与学习日历","五种小游戏","星星与成就","任务、错词与周报","切换学员与备份"};
    const int art[]={8,9,10,11,12,13,17,5,14,15};
    int ids[]={Study::DailyGoal,Study::OpenWords,Study::DrillCustom,Study::Mistakes,Study::Tests,
      Study::Overview,Study::Challenges,Study::MyIsland,Study::Family,Study::Accounts};
    for(int k=0;k<10;k++){
      int x=46+(k%5)*241,y=139+(k/5)*276;
      frame(x,y,222,254,26,Paper,Rule);
      sticker(art[k],x+111,y+79,104);
      label(name[k],x+111,y+164,33,Ink,Heavy,0);
      label(note[k],x+111,y+214,23,Muted,Body,0,204);
      zone(x,y,222,254,ids[k]);
    }
  }
  void plan(){
    heading("今日计划");
    label(Titles[active.id],1215,54,26,Green,Heavy,1);
    const char *names[]={"学习新词","听写练习","复习旧词","攻克错词"};
    const int ids[]={StudyNow,Practice,ReviewNow,Study::Mistakes};
    const int art[]={9,10,26,11};
    int ready=0,goals=0;
    for(int i=0;i<4;i++){
      int y=190+i*127,n=s.doneToday(i),t=s.goal(i);
      if(t){goals++;ready+=n>=t;}
      frame(48,y-53,1184,108,22);
      label(names[i],80,y,31,Ink,Heavy);
      sticker(art[i],236,y,48);
      snprintf(buf,sizeof buf,"%d / %d 词",n,t);
      label(t?buf:"不设目标",273,y-17,24,Green,Heavy);
      bar(273,y+15,287,n,t);
      button(Study::GoalDown+i,609,y-34,82,68,"-",None,2,37);
      snprintf(buf,sizeof buf,"%d",t);label(buf,749,y,29,Green,Heavy,0);
      button(Study::GoalUp+i,805,y-34,82,68,"+",None,2,35);
      bool avail=i==2?s.total(true)>0:i==3?s.errorCount()>0:true;
      button(avail?ids[i]:0,937,y-35,255,70,avail?(t&&n>=t?"继续练习":"去练习"):"暂时没有",None,avail?0:4,26);
    }
    label(!s.today?"请在家长中心同步手机时间。":ready==goals?"今天的目标已完成，去我的小岛看看吧！":"新学目标不超过本册词数，其他目标可设为 0。",640,668,24,Muted,Body,0);
  }
  void errors(){
    heading("错词本");
    int count=s.errorCount();
    snprintf(buf,sizeof buf,"%d 词   ·   连续独立答对三次后移出",count);
    label(buf,322,54,24,Muted,Body,-1,600);
    if(!count){sticker(6,640,289,164);label("没有待练的错词",640,442,40,Green,Heavy,0);return;}
    button(Study::SmartPractice,964,16,265,74,"专项复习",AgainIcon);
    for(int k=0;k<6;k++){
      int id=s.rankAt(s.rankPage*6+k); if(id<0)break;
      auto &w=s.stats.words[id];auto &c=active.rows[id];
      int x=48+(k%2)*602,y=131+(k/2)*145;
      frame(x,y,582,129,20);
      label(c.word,x+18,y+35,33,Ink,Title,-1,340);
      snprintf(buf,sizeof buf,"认词 %d  拼写 %d",w.meaning,w.spelling);
      label(buf,x+560,y+35,22,Coral,Heavy,1,177);
      if(w.last[0])snprintf(buf,sizeof buf,"上次拼写   %s",w.last);
      label(w.last[0]?buf:c.zh,x+19,y+89,24,Muted,Body,-1,404);
      snprintf(buf,sizeof buf,"已答对 %d/3",w.clean);
      label(buf,x+561,y+90,21,Green,Heavy,1,127);
      zone(x,y,582,129,Study::ErrorCard+id);
    }
    shelfPager(s.rankPage,count);
    label("点词条看例句或练习跟读",1222,629,25,Muted,Body,1);
  }
  static void dateText(int date,char *out){
    if(!date){snprintf(out,20,"未校时");return;}
    int yr=0;--date;
    while(date>=365+(yr%4==0)){date-=365+(yr%4==0);yr++;}
    int m=1;int len[]={31,28+int(yr%4==0),31,30,31,30,31,31,30,31,30,31};
    while(m<12&&date>=len[m-1])date-=len[m++-1];
    snprintf(out,20,"%02d/%02d",m,date+1);
  }
  void report(){
    heading("学习报告");
    auto &t=s.stats;
    const char *tabs[]={"学习趋势","打卡日历","考试记录"};
    for(int i=0;i<3;i++)button(Study::Graph+i,578+i*220,17,205,72,tabs[i],None,s.reportTab==i?0:2,26);
    const char *labels[]={"已掌握","认词正确率","拼写正确率","学习时长","连续学习"};
    for(int i=0;i<5;i++){
      int x=45+i*241;
      frame(x,134,222,132,22,i?Paper:Pale);
      label(labels[i],x+111,168,23,Muted,Body,0);
      if(!i)snprintf(buf,sizeof buf,"%d / %d",s.mastered3(),active.count);
      if(i==1)snprintf(buf,sizeof buf,"%d%%",percent(t.correct-t.spellOK,t.total-t.spell));
      if(i==2)snprintf(buf,sizeof buf,"%d%%",percent(t.spellOK,t.spell));
      if(i==3)snprintf(buf,sizeof buf,"%d 分钟",int(t.seconds/60));
      if(i==4)snprintf(buf,sizeof buf,"%d 天",int(t.streak));
      label((i==1&&t.total==t.spell)||(i==2&&!t.spell)||(i==4&&!s.today)?"—":buf,x+111,219,32,Green,Heavy,0,195);
    }
    // Day 0 holds undated practice. It must not be repeated across the chart.
    if(!s.today && s.reportTab!=2){
      frame(48,304,1184,368,25,Paper,Rule);
      sticker(8,640,381,100);
      label("设备日期尚未校准",640,465,34,Ink,Heavy,0);
      label("请用手机同步时间，再查看学习趋势和打卡日历。",640,520,26,Muted,Body,0);
      button(Study::Family,492,565,296,78,"家长中心",None,0,28);
      return;
    }
    if(s.reportTab==0){
      label("最近七天  ·  练习次数",52,317,29,Ink,Heavy);
      snprintf(buf,sizeof buf,"本册共 %d 次   ·   独立答对 %d 次",int(t.total),int(t.correct));
      label(buf,1227,317,25,Muted,Body,1);
      int top=1,values[7]={};
      for(int k=0;k<7;k++){
        int day=larger(0,int(s.today)-6+k);auto &v=t.calendar[day%35];
        values[k]=day==v.date?v.answers:0;top=larger(top,values[k]);
      }
      for(int k=0;k<7;k++){
        int x=135+k*168,h=193*values[k]/top;
        rect(x-43,405,86,204,Pale,18);
        if(h)rect(x-43,609-larger(12,h),86,larger(12,h),Accent,12);
        snprintf(buf,sizeof buf,"%d",values[k]);label(buf,x,375,24,Green,Heavy,0);
        dateText(larger(0,int(s.today)-6+k),buf);label(k==6?"今天":buf,x,647,23,Muted,Body,0);
      }
    }else if(s.reportTab==1){
      snprintf(buf,sizeof buf,"过去 28 天     ·     累计学习 %d 天",t.days);
      label(buf,52,315,27,Ink,Heavy);
      for(int k=0;k<28;k++){
        int date=larger(0,int(s.today)-27+k),x=49+k%7*171,y=357+k/7*83;
        auto &v=t.calendar[date%35];bool done=date&&v.date==date&&v.answers;
        frame(x,y,155,69,16,done?Pale:Paper,k==27?Green:Rule);
        dateText(date,buf);label(buf,x+66,y+34,24,done?Green:Muted,Body,0);
        if(done)icon(Tick,x+127,y+33,Green,Pale);
      }
    }else{
      label("最近十次考试",52,309,27,Ink,Heavy);
      if(!t.nExams)label("完成单元考试后，这里会显示成绩。",640,484,30,Muted,Body,0);
      for(int k=0;k<smaller(t.nExams,10);k++){
        int x=49+(k%2)*600,y=352+k/2*68;
        frame(x,y,577,60,15);
        dateText(t.examDays[k],buf);label(buf,x+30,y+30,24,Muted);
        bar(x+157,y+24,245,t.scores[k],100);
        snprintf(buf,sizeof buf,"%d 分",t.scores[k]);label(buf,x+544,y+30,26,Green,Heavy,1);
      }
    }
  }
  void profiles(){
    heading("学习档案");
    if(s.confirm||s.daily.blocked())label("每位学员的学习记录独立保存",1220,53,24,Muted,Body,1);
    else button(Study::ManageProgress,997,17,231,72,"管理进度",Book,1,26);
    const bool pending=s.confirm!=0;
    for(int i=0;i<3;i++){
      int x=48+i*401;
      bool current=s.profile==i,selected=s.confirm==Study::UseProfile+i;
      frame(x,144,380,199,22,current?Pale:Paper,current||selected?Green:Rule);
      sticker(20+i,x+85,243,116);
      snprintf(buf,sizeof buf,"学员 %d",i+1);
      label(buf,x+169,218,35,Ink,Heavy);
      label(current?"正在学习":"切换学员",x+170,276,25,pending&&!current&&!selected?Muted:Green);
      if(current)sticker(19,x+333,242,54);
      if(!current && !pending)zone(x,144,380,199,Study::UseProfile+i);
    }
    label("本册备份",56,407,32,Ink,Heavy);
    sticker(27,222,407,46);
    snprintf(buf,sizeof buf,"学员 %d   ·   %s",s.profile+1,Titles[active.id]);
    label(buf,263,407,25,Green,Heavy,-1,452);
    label("自动保存最近两份记录，可额外手动保留一个还原点。",55,465,24,Muted,Body);
    button(pending?0:Study::MakeCopy,738,395,225,78,"备份本册",None,pending?4:2,28);
    button(pending?0:Study::RestoreCopy,982,395,241,78,"恢复本册",None,pending?4:1,28);
    if(pending){
      const bool restore=s.confirm==Study::RestoreCopy;
      frame(32,522,1216,148,24,restore?Amber:Pale,Rule);
      if(s.confirm==Study::MakeCopy)
        snprintf(buf,sizeof buf,"更新学员 %d 的%s手动备份？",s.profile+1,Titles[active.id]);
      else if(restore)
        snprintf(buf,sizeof buf,"用备份覆盖学员 %d 的%s学习进度？",s.profile+1,Titles[active.id]);
      else
        snprintf(buf,sizeof buf,"切换到学员 %d 的%s学习档案？",s.confirm-Study::UseProfile+1,Titles[active.id]);
      label(buf,55,596,27,Ink,Heavy,-1,650);
      button(Study::ResetConfirmation,735,554,222,84,"取消",None,1);
      button(ConfirmProfile,976,554,248,84,"确认");
    }else if(s.notice)label(s.notice==1?"操作已完成":"没有可用备份或存储失败",640,598,29,s.notice==1?Green:Coral,Heavy,0);
  }
  void restScreen(){
    const auto &d=s.daily;
    frame(138,60,1004,592,36,Paper);
    if(d.clockOK)sticker(5,640,181,154);
    else{dot(640,181,77,Pale);sticker(8,640,181,104);}
    label(d.clockOK?"今天的学习时间已用完":"设备日期尚未校准",640,316,46,Ink,Heavy,0);
    snprintf(buf,sizeof buf,"学员 %d   ·   今日已用 %u 分钟   ·   每日限时 %u 分钟",
             s.profile+1,unsigned(d.seconds/60),unsigned(d.minutes));
    label(buf,640,388,29,Green,Heavy,0,936);
    label(d.clockOK?"先休息一下，明天再来吧！":"请在家长中心同步手机时间。",640,451,27,Muted,Body,0);
    button(Study::Accounts,265,519,350,88,"切换学员",None,1,30);
    button(Study::Family,665,519,350,88,"家长中心",None,0,30);
  }
  void missingCard(){
    sticker(27,640,148,128);label("等待教材",640,263,46,Ink,Heavy,0);
    label("请插入存有词屿教材的 SD 卡，或通过 USB 同步。",640,361,28,Muted,Body,0);
    button(RefreshBooks,460,461,360,91,"重新读卡",AgainIcon);
  }
