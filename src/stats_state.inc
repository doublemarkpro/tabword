  Stats3 stats;
  int profile=0,rankPage=0,reportTab=0,confirm=0,notice=0;
  bool slow=false,backupOK=false;
  DailyLimit daily;
  bool timedLearning()const{
    return page==Quiz || page==Detail || page==Spell || page==GamePlay ||
           page==DrillRun || page==VoiceLab || page==Lexicon;
  }
  bool enforceRest(){
    if(page==Locked)return false;
    if(!daily.blocked()){
      if(page!=Rest)return false;
      page=Home;return true;
    }
    if(page==Rest || page==FamilyLink || page==Profiles || page==NoCard)return false;
    dStop();voiceRequest=0;page=Rest;sound=Quiet;
    return true;
  }
  enum { OpenCenter=1100, DailyGoal, OpenWords, DrillCustom, Mistakes, Tests, Overview, Challenges, MyIsland, Family, Accounts, GoalDown=1120,GoalUp=1126,SmartPractice=1131,Graph,Calendar,Grades,ResetConfirmation,MakeCopy,RestoreCopy,UseProfile=1140,ErrorCard=1200 };
  int mastered3()const{
    int n=0;for(int i=0;i<active.count;i++){
      auto &w=stats.words[i];n+=w.readLevel>=2&&w.spellLevel>=2&&!w.retry;
    }return n;
  }
  int errorCount()const{
    int n=0;for(int i=0;i<active.count;i++)n+=bool(stats.words[i].retry || p.rec[i].retry);return n;
  }
  int rankAt(int k)const{
    for(int i=0;i<active.count;i++)if(stats.words[i].retry||p.rec[i].retry){
      int order=0;
      for(int j=0;j<active.count;j++)if(stats.words[j].retry||p.rec[j].retry)
        order+=stats.words[j].errors>stats.words[i].errors||(stats.words[j].errors==stats.words[i].errors&&j<i);
      if(order==k)return i;
    }
    return -1;
  }
  void rollDay(){
    if(stats.date==today)return;
    stats.date=today;
    auto &d=stats.calendar[today%35];
    if(d.date!=today){d=Day3{};d.date=today;}
    stats.learned=d.fresh;stats.dictated=d.drill;stats.reviewed=d.review;stats.fixed=d.fixed;
  }
  void postExam(int score){
    int n=smaller(9,stats.nExams);
    for(int i=n;i>0;i--){stats.scores[i]=stats.scores[i-1];stats.examDays[i]=stats.examDays[i-1];}
    stats.scores[0]=score;stats.examDays[0]=today;
    stats.bestExam=larger(stats.bestExam,score);stats.nExams=smaller(10,stats.nExams+1);dirty=true;
  }
  // Keep the v2.2 progress record byte-compatible. All new counters live on SD.
  void record3(int index,int type,bool correct,bool aided,const char *wrong=nullptr){
    if(index<0||index>=active.count)return;
    rollDay();
    auto &r=p.rec[index];auto &w=stats.words[index];
    auto &d=stats.calendar[today%35];bool success=correct&&!aided;
    if(today && stats.lastDay!=today){
      stats.streak=stats.lastDay+1==today?stats.streak+1:1;
      stats.lastDay=today;++stats.days;
    }
    if(!r.seen){++stats.learned;++d.fresh;}
    else {++stats.reviewed;++d.review;}
    if(type==1){++stats.dictated;++d.drill;++stats.spell;stats.spellOK+=success;}
    ++stats.total;++d.answers;
    auto &skill=type==1?w.spellLevel:w.readLevel;
    if(success){
      ++stats.stars;++stats.correct;++d.ok;
      if(skill<6)++skill;
      if(w.retry&&++w.clean>=3){w.clean=w.retry=0;++stats.fixed;++d.fixed;}
      r.retry=false;
      constexpr uint16_t gap[]={1,3,7,14,30};
      int level=smaller(r.level,4);
      if(w.retry)level=0;
      if(w.errors && skill<2)level=0;
      r.due=today?uint16_t(today+gap[level]):0;
      r.level=smaller(level+1,4);
    }else{
      if(!correct){
        ++w.errors;
        if(type==1){++w.spelling;if(wrong&&*wrong)snprintf(w.last,sizeof w.last,"%s",wrong);}
        else ++w.meaning;
        r.saved=true;
      }
      w.clean=0;w.retry=1;skill=0;
      r.retry=true;r.level=0;r.due=0;
    }
    r.seen=true;dirty=true;
  }
  uint16_t &goal(int i){return i==0?stats.target:i==1?stats.dictGoal:i==2?stats.reviewGoal:stats.fixGoal;}
  int doneToday(int i)const{return i==0?stats.learned:i==1?stats.dictated:i==2?stats.reviewed:stats.fixed;}
  void centerTap(int a){
    if(a==Back){
      page=page==Center?Home:Center;confirm=notice=0;sound=Stop;return;
    }
    if(page==Center){
      rankPage=reportTab=notice=confirm=0;slow=false;
      switch(a){
        case DailyGoal:page=Plan;break;
        case OpenWords:startDrill(Lexicon);break;
        case DrillCustom:startDrill(DrillHub);break;
        case Tests:startDrill(ExamHub);break;
        case Mistakes:page=Errors;break;
        case Overview:page=Report;break;
        case Challenges:startGame(Games);break;
        case MyIsland:startGame(Island);break;
        case Family:beginFamily();break;
        case Accounts:page=Profiles;break;
      }
    }else if(page==Plan){
      if(a>=GoalDown&&a<GoalDown+4){auto &v=goal(a-GoalDown);v=larger(a==GoalDown?smaller(active.count,5):0,5*((int(v)-1)/5));dirty=true;}
      if(a>=GoalUp&&a<GoalUp+4){
        auto &v=goal(a-GoalUp);
        int ceiling=a==GoalUp?smaller(20,active.count):20;
        v=smaller(ceiling,int(v)+5);
        dirty=true;
      }
      if(a==StudyNow)beginRound(Course);
      if(a==Practice)beginRound(Dictate);
      if(a==ReviewNow&&total(true))beginRound(Due);
      if(a==Mistakes)page=Errors;
    }else if(page==Report){
      if(a==Graph)reportTab=0;
      if(a==Calendar)reportTab=1;
      if(a==Grades)reportTab=2;
      if(a==Family && !today && reportTab!=2)beginFamily();
    }else if(page==Errors){
      if(a==PrevList&&rankPage)--rankPage;
      if(a==NextList&&(rankPage+1)*6<errorCount())++rankPage;
      if(a>=ErrorCard&&a<ErrorCard+active.count){mode=BrowseError;length=1;q[0]=a-ErrorCard;step=0;picked=-2;page=Detail;sound=Word;}
      if(a==SmartPractice&&errorCount()){
        length=smaller(Batch,errorCount());
        for(int i=0;i<length;i++)q[i]=rankAt(i);
        step=wins=0;mode=ErrorsRound;enter();
      }
    }else if(page==Profiles){
      // The device handles ConfirmProfile. Keep its target fixed until the
      // pending request has been cancelled, confirmed or left via Back.
      if(a==ResetConfirmation){confirm=notice=0;return;}
      if(confirm)return;
      if(a==MakeCopy || a==RestoreCopy ||
         (a>=UseProfile && a<UseProfile+3 && a-UseProfile!=profile)){
        notice=0;confirm=a;
      }
    }
  }
