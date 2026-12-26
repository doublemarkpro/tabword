  // Transient practice state. The course, quick dictation and shelf cursors stay independent.
  enum DrillAction {
    DBegin=2000, DAll, DSlow, DHint, DPaper, DRetry, DListen, DHide, DSpeed, DDetails,
    DUnit=2010, DFilter=2020, DOrder=2023, DPrompt=2026, DRepeat=2029, DSize=2032,
    DClock=2037, DFeedback=2040, DPlay=2100, DSave=2350
  };
  Page dOrigin=DrillHub;
  int dMask=1, dFilter=0, dOrder=0, dSize=1, dExamSize=2, dPrompt=0, dRepeat=1, dSeconds=8;
  bool dSlow=false, dHint=true, dPaper=false, dImmediate=false;
  int dUnit=0, dLeaf=0, dPlaying=-1, dAt=0, dLen=0, dCorrect=0, dReport=0;
  int dQueue[Count]={};
  uint8_t dKind[Count]={}, dVerdict[Count]={};
  bool dAuto=false, dHidden=false, dShown=false, dRedo=false, dOnlyMissed=false;
  uint32_t dSince=0, dWait=0;
  int dLeft=0, dMore=0;
  bool dArmed=false;

  bool isDrillPage() const {
    return page==DrillHub || page==ExamHub || page==Lexicon || page==DrillRun || page==DrillResult;
  }
  bool dWritten() const {return dOrigin==DrillHub && dPaper;}
  bool dAudioOK() const {return audio && playbackVolume()>0 && !routeFault && !routeWaiting;}
  int dCountMask() const {return (1<<active.lessons)-1;}
  bool dError(int i) const {return stats.words[i].retry || p.rec[i].retry;}
  bool dEligible(int i) const {
    return (dMask&(1<<active.rows[i].unit)) && (dOrigin!=DrillHub ||
      !dFilter || (dFilter==1?p.rec[i].saved:dError(i)));
  }
  int dAvailable() const {
    int n=0;
    for(int i=0;i<active.count;++i)n+=dEligible(i);
    return n;
  }
  int dLimit() const {
    const int limit[]={5,10,15,20,Count};
    return limit[dOrigin==ExamHub?dExamSize:dOrigin==Lexicon?1:dSize];
  }
  int dPriority(int i) const {return (dError(i)?65536:0)+stats.words[i].errors;}
  int dScore() const {return (100*dCorrect+dLen/2)/larger(dLen,1);}
  int dResultCount() const {return dOnlyMissed?dLen-dCorrect:dLen;}
  int dResultAt(int offset) const {
    for(int i=0;i<dLen;++i)
      if((!dOnlyMissed || dVerdict[i]!=1) && offset--==0)return i;
    return -1;
  }
  void dStop() {
    dWait=0;dLeft=dMore=0;dAuto=dArmed=slow=false;
    sound=Stop;
  }
  void startDrill(Page dest) {
    dStop();
    page=dOrigin=dest;
    dUnit=p.unit<active.lessons?p.unit:0;
    dMask=1<<dUnit;
    dLeaf=0;dPlaying=-1;dHidden=false;
  }
  void dSchedule(uint32_t ms) {dWait=ms;dArmed=false;}
  void dPlayWord(int i,bool reduced) {
    q[0]=i;step=0;slow=reduced;sound=Word;
  }
  uint32_t dInterval() const {
    // Two samples/byte at 16 kHz, with a gap even after a slow reading.
    return card().voice.size*(slow?3u:2u)/16u+720;
  }
  void dLexPlay(int i,bool series) {
    dStop();dAuto=series;dPlaying=i;
    dLeaf=(i-active.starts[dUnit])/PerPage;
    dPlayWord(i,false);
    if(series)dSchedule(dInterval());
  }
  void dRead(int times) {
    dPlayWord(dQueue[dAt],dOrigin==DrillHub && dSlow);
    dMore=times-1;
    dSchedule(dMore || (dWritten()&&!dShown)?dInterval():0);
  }
  void dQuestion() {
    dStop();dShown=false;helped=false;picked=-2;
    q[0]=dQueue[dAt];step=0;
    const int kind=dKind[dAt]; // 0 read, 1 listen, 2 dictation, 3 translate
    if(kind>=2)spelling();
    else {
      const auto prior=p.chinese;
      p.chinese=1;choices();p.chinese=prior;
    }
    page=DrillRun;
    sound=Stop;
    if(dWritten())dLeft=dSeconds;
    if(kind==1 || kind==2)dRead(dOrigin==DrillHub?dRepeat:1);
    else if(dWritten())dSchedule(1000);
  }
  void dBegin(bool retry=false) {
    int n=0;
    if(retry) {
      for(int j=0;j<dLen;j++)if(dVerdict[j]!=1){
        dQueue[n]=dQueue[j];dKind[n++]=dKind[j];
      }
    } else {
      for(int i=0;i<active.count;i++)if(dEligible(i))dQueue[n++]=i;
      if(dOrigin!=DrillHub || dOrder==1)shuffle(dQueue,n);
      else if(dOrder==2) {
        // Stable ordering keeps equal-priority words in their textbook order.
        for(int i=1;i<n;i++) {
          const int id=dQueue[i];int j=i;
          while(j && dPriority(id)>dPriority(dQueue[j-1])){dQueue[j]=dQueue[j-1];--j;}
          dQueue[j]=id;
        }
      }
      n=smaller(n,dLimit());
      for(int i=0;i<n;i++)
        dKind[i]=dOrigin==ExamHub?i%3:dOrigin==Lexicon?0:dPrompt==0?2:dPrompt==1?3:1;
    }
    if(!n)return;
    dRedo=retry;
    dLen=n;dAt=dCorrect=dReport=0;
    memset(dVerdict,0,sizeof dVerdict);
    dQuestion();
  }
  void dAdvance() {
    dStop();
    if(dAt+1<dLen){++dAt;dQuestion();return;}
    page=DrillResult;dOnlyMissed=dCorrect<dLen;dReport=0;
    if(dOrigin==ExamHub && !dRedo)postExam(dScore());
  }
  void dGrade(bool ok) {
    if(dVerdict[dAt])return;
    dStop();
    bool writing=dKind[dAt]>=2;
    record3(dQueue[dAt],writing?1:0,ok,helped,!ok && writing && !dWritten()?letters:nullptr);
    dVerdict[dAt]=ok?(helped?3:1):2;
    dCorrect+=ok && !helped;
    if(!dWritten() && ((dOrigin==DrillHub && dImmediate) || dOrigin==Lexicon)){
      dShown=true;dRead(1);
    }else dAdvance();
  }
  void dRevealPaper() {
    dStop();dShown=true;
    dRead(1);
  }
  bool drillTick(uint32_t now) {
    if(!dWait || (page!=Lexicon && page!=DrillRun))return false;
    if(!dArmed){dSince=now;dArmed=true;return false;}
    if(uint32_t(now-dSince)<dWait)return false;
    dWait=0;
    if(page==Lexicon && dAuto) {
      if(dPlaying+1<active.starts[dUnit]+active.lengths[dUnit])dLexPlay(dPlaying+1,true);
      else dStop();
    }else if(page==DrillRun && !dShown) {
      if(dMore>0)dRead(dMore);
      else if(dWritten() && dLeft>0) {
        if(--dLeft==0)dRevealPaper();
        else dSchedule(1000);
      }
    }
    return true;
  }
  void dRunTap(int a) {
    int kind=dKind[dAt];
    if(a==Replay && (dShown || kind!=3)){dRead(1);return;}
    if(dShown) {
      if(a==HearExample){sound=Sentence;return;}
      if(dWritten()){
        if(a==Check || a==DontKnow)dGrade(a==Check);
      }else if(a==Advance)dAdvance();
      return;
    }
    if(dWritten()){
      if(a==Reveal)dRevealPaper();
      return;
    }
    if(a==DontKnow){dGrade(false);return;}
    if(kind<2){
      if(a>=Choice && a<Choice+4){picked=a-Choice;dGrade(picked==answer);}
      return;
    }
    if(a==Erase && typed)letters[--typed]=0;
    if(a>=Letter && a<Letter+26 && typed<need)letters[typed++]=char('a'+a-Letter);
    if(a==Hint && dOrigin==DrillHub && dHint && typed<need) {
      helped=true;
      for(int i=0;i<typed;i++)if(letters[i]!=expect[i]){typed=i;break;}
      letters[typed]=expect[typed];++typed;letters[typed]=0;
    }
    if(a==Check && typed==need)dGrade(!strcmp(letters,expect));
  }
  void drillTap(int a) {
    sound=Quiet;
    if(a==Back) {
      dStop();page=(page==DrillRun || page==DrillResult)?dOrigin:Center;
      return;
    }
    if(page==DrillRun){dRunTap(a);return;}
    if(page==DrillResult){
      if(a==DRetry && dCorrect<dLen)dBegin(true);
      else if(a==DDetails && dCorrect<dLen){dOnlyMissed=!dOnlyMissed;dReport=0;}
      else if(a==PrevList && dReport)--dReport;
      else if(a==NextList && (dReport+1)*PerPage<dResultCount())++dReport;
      else if(a>=DPlay && a<DPlay+active.count)dPlayWord(a-DPlay,false);
      return;
    }
    if(a>=DUnit && a<DUnit+active.lessons){
      int u=a-DUnit;
      if(page==Lexicon){dStop();dMask=1<<u;dUnit=u;dLeaf=0;dPlaying=-1;}
      else dMask^=1<<u;
      return;
    }
    if(a==DBegin){dBegin();return;}
    if(page==Lexicon){
      if(a==DListen){
        if(dAuto)dStop();
        else dLexPlay(active.starts[dUnit]+dLeaf*PerPage,true);
      }else if(a==DHide)dHidden=!dHidden;
      else if(a==PrevList || a==NextList) {
        dStop();dPlaying=-1;
        dLeaf=larger(0,smaller((active.lengths[dUnit]-1)/PerPage,dLeaf+(a==NextList?1:-1)));
      }else if(a>=DPlay && a<DPlay+active.count && active.rows[a-DPlay].unit==dUnit)
        dLexPlay(a-DPlay,false);
      else if(a>=DSave && a<DSave+active.count && active.rows[a-DSave].unit==dUnit)
        saveOnShelf(a-DSave,!p.rec[a-DSave].saved);
      return;
    }
    if(a==DAll)dMask=dMask==dCountMask()?0:dCountMask();
    if(a>=DSize && a<DSize+5)(page==ExamHub?dExamSize:dSize)=a-DSize;
    if(page!=DrillHub)return;
    if(a>=DFilter && a<DFilter+3)dFilter=a-DFilter;
    if(a>=DOrder && a<DOrder+3)dOrder=a-DOrder;
    if(a>=DPrompt && a<DPrompt+3){dPrompt=a-DPrompt;if(dPrompt==2)dPaper=false;}
    if(a>=DRepeat && a<DRepeat+3)dRepeat=a-DRepeat+1;
    if(a>=DClock && a<DClock+3)dSeconds=a==DClock?5:a==DClock+1?8:12;
    if(a>=DFeedback && a<DFeedback+2)dImmediate=a==DFeedback+1;
    if(a==DSlow)dSlow=!dSlow;
    if(a==DHint)dHint=!dHint;
    if(a==DPaper){dPaper=!dPaper;if(dPaper && dPrompt==2)dPrompt=0;}
  }
