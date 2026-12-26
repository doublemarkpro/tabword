  // Included in Study. A round is transient, never part of the course cursor.
  // Each distinct target can report exactly one result, even after retries.
  enum GameAction {
    GIsland=4000, GMenu, GRestart, GNext, GListen, GHelp, GHide,
    GChoose=4010, GPick=4020
  };
  enum GameKind { GMemory, GBoat, GFish, GPairs, GBeacon, GCount };
  enum GamePhase { GPlay, GPreview, GMismatch, GAnswer, GDone };
  struct RoundGame {
    int kind=0, phase=GPlay, count=0, solved=0, earned=0, tries=0;
    int ids[5]={}, pairs[8]={}, first=-1, other=-1, last=-1;
    int pick[4]={}, choices=0, answer=0;
    int chars[10]={}, size=0, built=0;
    int flash=-1, hint=-1;
    unsigned used=0, matched=0, reported=0, assisted=0;
    uint32_t since=0;
    bool armed=false;
    bool pairsGame() const {return kind==GMemory || kind==GPairs;}
    bool complete(int i) const {return (matched&(1u<<i))!=0;}
    bool done() const {return solved==count;}
  } game;

  void startGame(Page dest) {
    game=RoundGame{};
    page=dest; sound=Stop;
  }
  bool gameAudio() const {
    return audio && playbackVolume()>0 && !routeFault && !routeWaiting;
  }
  void gameVoice(int index) {
    q[0]=index; step=0; sound=gameAudio()?Word:Stop;
  }
  // Filter homophones even if their IPA entries use different reduced forms.
  static int gameHomophone(const char *w) {
    static const char *const groups[][4]={
      {"steal","steel",nullptr,nullptr},
      {"to","too","two",nullptr},{"four","for",nullptr,nullptr},
      {"I","eye",nullptr,nullptr},{"see","sea",nullptr,nullptr},
      {"there","their","they're",nullptr},{"here","hear",nullptr,nullptr},
      {"be","bee",nullptr,nullptr},{"no","know",nullptr,nullptr},
      {"right","write",nullptr,nullptr},{"by","bye","buy",nullptr},
      {"hour","our",nullptr,nullptr},{"one","won",nullptr,nullptr},
      {"hi","high",nullptr,nullptr},{"sun","son",nullptr,nullptr},
      {"wear","where",nullptr,nullptr},{"read","red",nullptr,nullptr}
    };
    for(int j=0;j<int(sizeof(groups)/sizeof(groups[0]));++j)
      for(auto name:groups[j]) if(name && !strcmp(w,name)) return j+1;
    return 0;
  }
  static bool gameConflict(int a,int b) {
    const Card &x=active.rows[a],&y=active.rows[b];
    if(clash(a,b) || !strcmp(x.word,y.word) || !strcmp(x.ipa,y.ipa))return true;
    int h=gameHomophone(x.word);
    return h && h==gameHomophone(y.word);
  }
  static bool boatWord(int i) {
    const char *w=active.rows[i].word;
    int n=int(strlen(w));
    if(n<2 || n>10)return false;
    bool mixed=false;
    for(int k=0;k<n;++k){
      if(!letter(w[k]))return false;
      mixed|=lower(w[k])!=lower(w[0]);
    }
    return mixed;
  }
  void gameQuestion() {
    auto &g=game;
    g.phase=GPlay; g.flash=g.hint=-1; g.used=0; g.built=0;
    if(g.done()){g.phase=GDone;return;}
    const int target=g.ids[g.solved];
    if(g.kind==GBoat) {
      const char *w=active.rows[target].word;
      g.size=int(strlen(w));
      for(int i=0;i<g.size;++i)g.chars[i]=int(lower(w[i]));
      shuffle(g.chars,g.size);
      bool same=true;
      for(int i=0;i<g.size;++i)same&=g.chars[i]==int(lower(w[i]));
      if(same){
        int first=g.chars[0];
        for(int i=1;i<g.size;++i)g.chars[i-1]=g.chars[i];
        g.chars[g.size-1]=first;
      }
    } else {
      g.choices=1;g.pick[0]=target;
      int pool[Count],n=active.lengths[p.unit];
      for(int i=0;i<n;++i)pool[i]=active.starts[p.unit]+i;
      shuffle(pool,n);
      for(int k=0;k<n && g.choices<4;++k){
        int i=pool[k];bool ok=true;
        for(int j=0;j<g.choices;++j)if(gameConflict(i,g.pick[j])){ok=false;break;}
        if(ok)g.pick[g.choices++]=i;
      }
      if(g.choices<2){g.count=g.solved;g.phase=GDone;return;}
      shuffle(g.pick,g.choices);
      for(int i=0;i<g.choices;++i)if(g.pick[i]==target)g.answer=i;
    }
    q[0]=target;step=0;
    if(g.kind!=GBeacon || g.solved==2)gameVoice(target);
    else sound=Stop;
  }
  void gameBegin(int kind) {
    startGame(GamePlay);
    auto &g=game;
    g.kind=kind;
    int pool[Count],n=active.lengths[p.unit];
    for(int i=0;i<n;++i)pool[i]=active.starts[p.unit]+i;
    shuffle(pool,n);
    // Prefer unambiguous picture prompts. Keep the Chinese caption on every
    // tile, including abstract units with no stand-alone picture prompts.
    int cap=g.pairsGame()?4:5;
    for(int pass=0;pass<=(kind==GPairs?1:0);++pass){
      for(int i=0;i<n && g.count<cap;++i){
        int v=pool[i];
        if(kind==GBoat && !boatWord(v))continue;
        if(kind==GPairs && active.rows[v].visual!=(pass==0))continue;
        bool accept=true;
        for(int j=0;j<g.count;++j)
          if(gameConflict(v,g.ids[j])) {accept=false;break;}
        if(accept)g.ids[g.count++]=v;
      }
    }
    if(g.count<(kind==GBoat?1:2)){g.count=0;g.phase=GDone;return;}
    if(!g.pairsGame()){gameQuestion();return;}
    // Two distinct decks: the first row shows English (or pictures), the
    // other row its matches. Never start with every pair in the same column.
    for(int i=0;i<g.count;++i)g.pairs[i]=g.pairs[i+g.count]=i;
    shuffle(g.pairs+g.count,g.count);
    bool aligned=true;
    for(int i=0;i<g.count;++i)aligned&=g.pairs[i+g.count]==i;
    if(aligned){
      g.pairs[g.count]=1;g.pairs[g.count+1]=0;
    }
    if(kind==GMemory)g.phase=GPreview;
  }
  void gameReport(int slot,bool correct,const char *wrong=nullptr) {
    auto &g=game;
    unsigned mask=1u<<slot;
    if(g.reported&mask)return;
    g.reported|=mask;
    bool aided=(g.assisted&mask)!=0;
    record3(g.ids[slot],g.kind==GBoat?1:0,correct,aided,wrong);
    if(correct && !aided)++g.earned;
  }
  void gamePair(int k) {
    auto &g=game;
    if(k<0 || k>=2*g.count || g.complete(g.pairs[k]))return;
    int slot=g.pairs[k];
    if(g.first<0 || (g.first<g.count)==(k<g.count)){
      g.first=g.first==k?-1:k;g.last=-1;
      if(g.first>=0 && (g.kind==GMemory)==(k<g.count))gameVoice(g.ids[slot]);
      return;
    }
    ++g.tries;
    int first=g.pairs[g.first];
    if(first!=slot) {
      g.other=k;g.phase=GMismatch;g.armed=false;
      // A memory miss is not a vocabulary mistake. A visible mismatch is.
      if(g.kind==GMemory)g.assisted|=1u<<first;
      else gameReport(first,false,active.rows[g.ids[slot]].word);
      return;
    }
    gameReport(slot,true);
    gameVoice(g.ids[slot]);
    g.matched|=1u<<slot;
    g.last=slot;g.first=-1;++g.solved;
    if(g.done()){g.phase=GAnswer;g.armed=false;}
  }
  void gamePick(int k) {
    auto &g=game;
    if(g.pairsGame()){gamePair(k);return;}
    if(g.done() || k<0 || k>=(g.kind==GBoat?g.size:g.choices) || (g.used&(1u<<k)))return;
    int slot=g.solved,i=g.ids[slot];
    const char *w=active.rows[i].word;
    ++g.tries;g.flash=-1;
    if(g.kind==GBoat){
      if(g.chars[k]!=lower(w[g.built])){
        char wrong[12]={};
        for(int j=0;j<g.built;++j)wrong[j]=lower(w[j]);
        wrong[g.built]=char(g.chars[k]);
        gameReport(slot,false,wrong);
        g.flash=k;g.armed=false;return;
      }
      g.used|=1u<<k;g.hint=-1;
      if(++g.built<g.size)return;
    } else if(k!=g.answer){
      g.used|=1u<<k;
      gameReport(slot,false,active.rows[g.pick[k]].word);
      g.flash=k;g.armed=false;return;
    }
    gameReport(slot,true);
    gameVoice(i);
    g.phase=GAnswer;++g.solved;g.hint=-1;
  }
  bool gameTap(int a) {
    auto &g=game;
    sound=Quiet;
    if(a==Back){startGame(page==GamePlay?Games:Center);return true;}
    if(a==GIsland || a==GMenu){startGame(a==GIsland?Island:Games);return true;}
    if(page==Games && a>=GChoose && a<GChoose+GCount){gameBegin(a-GChoose);return true;}
    if(page!=GamePlay)return false;
    if(a==GRestart && g.phase==GDone){gameBegin(g.kind);return true;}
    if(a==GHide && g.phase==GPreview){g.phase=GPlay;g.armed=false;return true;}
    if(a==GNext && g.phase==GAnswer){gameQuestion();return true;}
    if(a==GNext && g.phase==GMismatch){g.phase=GPlay;g.first=g.other=-1;return true;}
    if(a==GListen && !g.pairsGame() && (g.phase==GPlay || g.phase==GAnswer)){
      gameVoice(g.ids[g.solved-(g.phase==GAnswer)]);return true;
    }
    if(g.phase!=GPlay)return false;
    if(a==GHelp && !g.pairsGame() && !g.done()){
      g.assisted|=1u<<g.solved;
      if(g.kind==GBoat) {
        const char *w=active.rows[g.ids[g.solved]].word;
        for(int j=0;j<g.size;++j)if(!(g.used&(1u<<j))&&g.chars[j]==lower(w[g.built])){g.hint=j;break;}
      }else g.hint=g.answer;
      g.flash=-1;
      return true;
    }
    if(a>=GPick && a<GPick+10){gamePick(a-GPick);return true;}
    return false;
  }
  bool gameTick(uint32_t now) {
    // Debounce feedback without delay() or per-frame animation on the panel.
    auto &g=game;
    if(page!=GamePlay || (g.phase!=GMismatch && g.phase!=GPreview && g.flash<0))return false;
    if(!g.armed){g.since=now;g.armed=true;return false;}
    uint32_t wait=g.phase==GPreview?6000u:g.phase==GMismatch?1450u:850u;
    if(now-g.since<wait)return false;
    g.armed=false;g.flash=-1;
    if(g.phase==GPreview || g.phase==GMismatch){g.phase=GPlay;g.first=g.other=-1;}
    return true;
  }
