  // Included in UI. All gameplay visuals use the same RGB565 buffer and hit
  // list as lessons. Small sea scenes are drawn once per change of state.
  const char *gameTitle(int i) const {
    static const char *const names[]={"翻牌配对","字母拼船","听音捕鱼","图文消消乐","灯塔闯关","我的海岛"};
    return names[i];
  }
  int gameStars() const {return int(s.stats.stars>99999999u?99999999u:s.stats.stars);}
  RGB gameTint(RGB day,RGB dark) const {return night?dark:day;}
  void gamePanel(int x,int y,int w,int h,int r,RGB fill,RGB edge,int line=2){
    rect(x,y+4,w,h,mix(Base,Shadow,160),r);
    frame(x,y,w,h,r,fill,edge,line);
  }
  void gameSea(int x,int y,int w,int h){
    rect(x,y,w,h,gameTint(0xc2e6e2,0x305962),28);
    rect(x+2,y+2,w-4,h-4,gameTint(0xe4f6f9,0x172f43),26,gameTint(0xc8ede7,0x164248));
  }
  enum Voyage { IslandRoute, SpellingRoute, BeaconRoute };
  // The boat stops short of the dock. The waterline continues behind its base.
  void gameVoyage(int x,int y,int w,int h,int part,int total,Voyage route){
    const bool island=route==IslandRoute,beacon=route==BeaconRoute;
    gameSea(x,y,w,h);
    const int start=x+88,dock=x+w-101,cy=y+(beacon?h/2:island?105:117);
    const int spanX=dock-132-start,steps=larger(1,total);
    // Even half-steps are stopping points. Odd ones are numbered buoys.
    auto trackX=[&](int half){return start+(spanX*half+steps)/(2*steps);};
    const int cx=trackX(2*part);
    auto trackY=[&](int px){
      int t=smaller(100,larger(0,(px-start-50)*100/(dock-start-106)));
      int u=t*(100-t);
      int wave=u*u*(50-t)/(route==SpellingRoute?3950000:6500000);
      int slope=t*t*(300-2*t);
      int base=beacon?cy+18:y+(island?184:154);
      return base+wave+slope*(beacon?20:island?-44:8)/1000000;
    };
    if(!island && part==total)dot(dock,cy,beacon?81:86,gameTint(0xffecc3,0x58442b));
    const int clear=beacon?55:63;
    for(int px=start;px<=dock;px+=15){
      // The sail and the hull are separated by a transparent strip.
      if(px>cx-clear && px<cx+clear)continue;
      if(beacon){
        bool nearBuoy=false;
        for(int k=0;k<total;++k){
          int dx=px-trackX(2*k+1);
          if(dx>-34 && dx<34){nearBuoy=true;break;}
        }
        if(nearBuoy)continue;
      }
      dot(px,trackY(px),4,(px<cx||part==total)?Accent:gameTint(0x70aba8,0x67969c));
    }
    if(beacon)for(int k=0;k<total;++k){
      int bx=trackX(2*k+1),by=trackY(bx);
      bool passed=k<part,current=k==part;
      dot(bx,by,27,passed||current?Green:gameTint(0x9fcac9,0x497780));
      if(!passed)dot(bx,by,current?23:25,Paper);
      snprintf(buf,sizeof buf,"%d",k+1);
      label(buf,bx,by,26,passed?OnAccent:current?Green:Muted,Heavy,0);
    }
    sticker(island?5:4,dock,cy,beacon?150:154);
    sticker(1,cx,trackY(cx)-(beacon?20:24),beacon?108:126);
    if(island)sticker(2,x+w-129,y+h-40,54);
    else if(part==total)sticker(7,dock+(beacon?61:54),cy-(beacon?51:58),beacon?46:52);
  }
  void gameIsland() {
    heading("我的海岛");
    label(Titles[active.id],406,54,26,Green,Heavy);
    button(Study::GMenu,982,16,250,74,"去玩游戏",None,2,26);
    const auto &a=s.stats;
    int stars=gameStars();
    gameVoyage(48,133,627,247,stars%10,9,IslandRoute);
    snprintf(buf,sizeof buf,"%d 颗星",stars);
    int n=smaller(227,width(buf,29,Heavy));
    rect(69,149,86+n,62,Paper,31);
    sticker(7,103,180,47);
    label(buf,135,180,29,Ink,Heavy,-1,227);
    gamePanel(697,133,535,247,24,Paper,Rule);
    bool stamp=s.today && a.lastDay==s.today;
    label(!s.today?"时钟未设置":stamp?"今天已打卡":"今天还没打卡",730,180,32,Ink,Heavy);
    if(stamp){dot(1173,181,24,Green);icon(Tick,1173,181,OnAccent,Green);}
    snprintf(buf,sizeof buf,"连续 %d 天    ·    累计 %d 天",int(a.streak),int(a.days));
    label(buf,730,232,26,Green,Heavy,-1,470);
    int learned=s.today && a.date==s.today?int(a.learned):0;
    snprintf(buf,sizeof buf,"今日新词   %d / %d",learned,int(a.target));
    label(buf,730,288,25,Muted,Body,-1,458);
    bar(730,326,469,learned,int(a.target),14);
    label("成就徽章",49,428,30,Ink,Heavy);
    label("独立答对一个词，收集一颗星。",1230,428,24,Muted,Body,1);
    const int progress[]={stars,int(a.streak),int(s.mastered3()),int(a.bestExam)};
    const int goals[]={10,3,20,90},art[]={7,5,1,6};
    const RGB colors[]={0xffedc2,0xd3eee0,0xd9edff,0xffe3cf};
    const char *const names[]={"寻宝水手","坚持打卡","单词船长","满帆冲刺"};
    const char *const desc[]={"收集 10 颗星","连续学习 3 天","掌握 20 个词","测验达到 90 分"};
    for(int i=0;i<4;++i) {
      int x=48+301*i;
      bool got=progress[i]>=goals[i];
      gamePanel(x,466,281,211,23,got?Pale:Paper,got?Accent:Rule,got?3:2);
      dot(x+69,532,47,night?mix(Paper,colors[i],34):colors[i]);
      sticker(art[i],x+69,530,84);
      label(names[i],x+130,510,28,Ink,Heavy,-1,132);
      label(got?"已获得":"待解锁",x+130,554,23,got?Green:Muted,Heavy);
      label(desc[i],x+24,608,24,Muted,Body,-1,232);
      bar(x+24,643,232,progress[i],goals[i],10);
    }
  }
  void gameMenu() {
    heading("海岛游戏");
    snprintf(buf,sizeof buf,"%s   ·   %s   %s",Titles[active.id],active.number(s.p.unit),active.names[s.p.unit]);
    label(buf,365,54,26,Green,Heavy,-1,622);
    snprintf(buf,sizeof buf,"%d",gameStars());
    int n=smaller(144,width(buf,26,Heavy));
    rect(1155-n,23,n+77,60,gameTint(0xffefcd,0x4c3925),30);
    sticker(7,1186-n,53,44);
    label(buf,1214,53,26,Ink,Heavy,1,144);
    const char *const hints[]={"记住翻过的英文和中文","按顺序点字母，送小船出海",
      s.gameAudio()?"听单词，抓住对应的小鱼":"看中文，抓住对应的小鱼",
      "找出图片对应的英文","答对每一关，点亮灯塔","查看星星、打卡和成就"};
    const RGB shades[]={0xffebcd,0xd7f2ed,0xd9ecff,0xe8e4ff,0xffe0d5,0xdff1cf};
    for(int k=0;k<6;++k){
      int x=48+402*(k%3),y=142+276*(k/3);
      RGB shade=night?mix(Paper,shades[k],32):shades[k];
      rect(x,y+5,380,249,mix(Base,Shadow,185),26);
      rect(x,y,380,249,mix(shade,Rule,140),26);
      rect(x+2,y+2,376,245,shade,24,Paper);
      rect(x+20,y+18,54,48,Paper,17);
      snprintf(buf,sizeof buf,"%02d",k+1);
      if(k<5)label(buf,x+47,y+42,24,Green,Heavy,0);
      else sticker(7,x+47,y+42,37);
      sticker(k,x+190,y+78,138);
      label(gameTitle(k),x+190,y+169,32,Ink,Heavy,0,340);
      label(hints[k],x+190,y+215,23,Muted,Body,0,340);
      zone(x,y,380,249,k==5?Study::GIsland:Study::GChoose+k);
    }
  }
  void gameHeading() {
    auto &g=s.game;
    heading(gameTitle(g.kind));
    snprintf(buf,sizeof buf,"%s   ·   %s",active.number(s.p.unit),active.names[s.p.unit]);
    label(buf,352,54,24,Green,Heavy,-1,360);
    bar(758,47,214,g.solved,g.count,13);
    snprintf(buf,sizeof buf,"%d / %d",g.solved,g.count);
    label(buf,1044,53,25,Ink,Heavy,0);
    rect(1126,23,106,60,gameTint(0xffefcd,0x4c3925),30);
    sticker(7,1158,53,46);snprintf(buf,sizeof buf,"%d",g.earned);
    label(buf,1200,53,28,Ink,Heavy,0);
  }
  void gameResults() {
    auto &g=s.game;
    gamePanel(48,134,1184,387,28,Paper,Rule);
    rect(51,137,1178,381,gameTint(0xe1f4ec,0x1b3e45),25,Paper);
    sticker(g.count?6:5,640,224,150);
    // Count exactly the earned stars, including a zero-star assisted round.
    for(int k=0;k<g.earned;k++){
      int dx=2*k+1-g.earned;
      sticker(7,640+dx*39,399,57);
    }
    int lift=g.earned?0:27;
    label(!g.count?"这个单元的词不够":g.earned==g.count?"满星通关！":"顺利抵达！",640,333,44,Ink,Heavy,0);
    snprintf(buf,sizeof buf,"完成 %d 词    ·    获得 %d 颗星    ·    累计 %d 颗星",g.solved,g.earned,gameStars());
    label(g.count?buf:"换个单元再玩吧。",640,449-lift,29,Green,Heavy,0,1100);
    label("每个词只计一次，独立答对才能获得星星。",640,493-lift,23,Muted,Body,0);
    button(Study::GMenu,48,564,366,101,"换个游戏",None,1);
    button(Study::GIsland,445,564,387,101,"我的海岛",Book,2);
    if(g.count)button(Study::GRestart,862,564,370,101,"再玩一轮",None);
  }
  void gameBoard() {
    auto &g=s.game;
    bool memory=g.kind==Study::GMemory,peek=g.phase==Study::GPreview,miss=g.phase==Study::GMismatch;
    sticker(g.kind,82,156,66);
    label(memory?(peek?"记住位置，等牌盖上再配对":"翻开上下两排各一张卡"): "上排选图片，下排找英文",
          128,157,28,Green,Heavy,-1,694);
    if(peek)button(Study::GHide,983,120,249,76,"开始翻牌",None,0,26);
    else if(miss)button(Study::GNext,983,120,249,76,"再试一次",None,2,25);
    else if(g.done())button(Study::GNext,983,120,249,76,"看成绩",None,0,26);
    else if(g.first>=0)label(g.first<g.count?"再选一张下排的卡":"再选一张上排的卡",1230,157,25,Muted,Body,1);
    int slot=1204/g.count,w=slot-20;
    for(int k=0;k<g.count*2;++k){
      int pos=g.pairs[k],x=48+(k%g.count)*slot,cx=x+w/2;
      bool top=k<g.count,chosen=k==g.first||k==g.other;
      int y=top?214:(memory?452:507),h=memory?209:(top?274:155),cy=y+h/2;
      bool hidden=memory&&!peek&&!chosen;
      bool english=(memory==top);
      auto &c=active.rows[g.ids[pos]];
      if(g.complete(pos)){
        RGB fill=mix(Base,Pale,157);
        frame(x,y,w,h,23,fill,mix(Rule,Pale,128));
        if(top) {
          sticker(0,cx,cy-24,81);
          label(c.word,cx,cy+43,28,Green,Title,0,w-18);
        }else {
          dot(cx,cy-23,24,Green);
          icon(Tick,cx,cy-23,OnAccent,Green);
          label(c.zh,cx,cy+27,25,Green,Heavy,0,w-18);
        }
        continue;
      }
      if(hidden){
        RGB fill=top?gameTint(0xd8f1ef,0x204451):gameTint(0xffedce,0x47382c);
        RGB edge=top?gameTint(0x9dcfca,0x376677):gameTint(0xe6cda4,0x73593d);
        gamePanel(x,y,w,h,23,fill,edge);
        frame(x+10,y+10,w-20,h-20,15,fill,mix(fill,Paper,166),2);
        sticker(top?1:5,cx,cy-22,108);
        label(top?"英文":"中文",cx,cy+51,24,Ink,Heavy,0);
      }else {
        auto bg=chosen?(miss?Amber:Pale):Paper;
        gamePanel(x,y,w,h,22,bg,chosen?(miss?Coral:Green):Rule,chosen?4:2);
        if(!memory && top){
          image(c.image,cx-102,y+11,204,204,17,bg);
          label(c.zh,cx,y+244,25,Ink,Heavy,0,w-20);
        }else {
          label(english?c.word:c.zh,cx,cy,english?39:32,chosen&&miss?Coral:Ink,english?Title:Heavy,0,w-24);
          if(chosen)rect(cx-26,cy+42,52,5,miss?Coral:Green,2);
        }
      }
      if(g.phase==Study::GPlay)zone(x,y,w,h,Study::GPick+k);
    }
    const char *note=peek?"马上盖牌，也可以点右上角开始。":miss?"这两张不是一对，再找找。":
      g.done()?"全部配对成功！":g.last>=0?"配对成功！":"点同一排的另一张卡可以改选。";
    label(note,640,692,22,miss?Coral:g.last>=0||g.done()?Green:Muted,Body,0);
  }
  void gameFooter() {
    auto &g=s.game;
    bool resolved=g.phase==Study::GAnswer,canPlay=s.gameAudio();
    int i=g.solved-(resolved?1:0);
    if(resolved){
      const auto &c=active.rows[g.ids[i]];
      dot(77,639,27,Green);
      icon(Tick,77,639,OnAccent,Green);
      label(c.word,124,620,32,Ink,Title,-1,620);
      label(c.zh,124,663,25,Green,Heavy,-1,620);
      button(canPlay?Study::GListen:0,763,598,171,83,"重听",Audio,canPlay?2:4,25);
      button(Study::GNext,956,598,276,83,g.done()?"看成绩":"下一题",None);
    }else {
      bool incorrect=g.flash>=0;
      const char* text=incorrect?"再想一想，换一个试试。":g.hint>=0?"注意黄色提示。":
        g.kind==Study::GBoat?"按顺序点字母，小船就会向前。":
        g.kind==Study::GFish?(canPlay?"点小鱼，找到刚才听见的词。":"点小鱼，选出对应的英文。"):
        "选出正确答案，向灯塔前进。";
      if(incorrect || g.hint>=0) {
        RGB bg=incorrect?gameTint(0xffe7dc,0x452e2d):Amber;
        rect(48,602,smaller(672,width(text,25,Heavy)+103),74,bg,22);
        icon(incorrect?Xmark:Lamp,86,639,Coral,bg);
        label(text,125,639,25,incorrect?Coral:Ink,Heavy,-1,575);
      } else label(text,50,637,25,Muted,Body,-1,668);
      if(g.kind!=Study::GBeacon || g.solved%2==0)
        button(canPlay?Study::GListen:0,756,598,227,83,"听发音",Audio,canPlay?2:4,26);
      button(Study::GHelp,1003,598,229,83,"提示",Lamp,1,26);
    }
  }
  void gameBoat() {
    auto &g=s.game;
    auto &c=active.rows[g.ids[g.solved-(g.phase==Study::GAnswer)]];
    gameVoyage(48,130,680,238,g.built,g.size,SpellingRoute);
    gamePanel(748,130,484,238,23,Paper,Rule);
    image(c.image,764,146,206,206,18,Paper);
    label("拼一拼",989,192,24,Muted,Heavy);
    label(c.zh,989,250,32,Ink,Heavy,-1,229);
    snprintf(buf,sizeof buf,"%d 个字母",g.size);
    rect(988,288,157,49,Pale,17);
    label(buf,1066,312,23,Green,Heavy,0,147);
    int cell=smaller(112,1160/g.size),x=(1280-g.size*cell)/2;
    for(int j=0;j<g.size;++j,x+=cell){
      char key[]={j<g.built?c.word[j]:' ',0};
      if(j<g.built)label(key,x+cell/2,415,51,g.phase==Study::GAnswer?Green:Ink,Title,0);
      rect(x+14,452,cell-28,6,j<g.built?Green:j==g.built?Sun:Rule,3);
      bool used=g.used&(1u<<j);
      key[0]=char(g.chars[j]);
      if(used){
        rect(x+6,487,cell-12,81,Keypad,19);
        label(key,x+cell/2,524,36,mix(Keypad,Muted,156),Title,0);
      }else{
        gamePanel(x+6,484,cell-12,83,19,g.hint==j?Amber:Paper,
                  g.flash==j?Coral:g.hint==j?Sun:Rule,g.flash==j||g.hint==j?4:2);
        label(key,x+cell/2,524,43,Ink,Title,0);
        zone(x+6,484,cell-12,83,Study::GPick+j);
      }
    }
    gameFooter();
  }
  void gameFish(int x,int y,int w,int h,int k) {
    auto &g=s.game;
    bool caught=g.phase==Study::GAnswer && k==g.answer;
    bool gone=g.used&(1u<<k),hint=g.hint==k;
    const RGB hues[]={0xffede0,0xe4f5e8,0xe9f1ff,0xf3ebff};
    RGB bg=gone?Keypad:hint?Amber:caught?Pale:night?mix(Paper,hues[k],23):hues[k];
    RGB edge=gone?Coral:hint?Sun:caught?Green:mix(bg,Accent,78);
    int cy=y+h/2;
    gamePanel(x,y,w,h,28,bg,edge,caught||hint||g.flash==k?4:2);
    if(gone || caught){
      dot(x+56,cy,29,caught?Green:Paper);
      icon(caught?Tick:Xmark,x+56,cy,caught?OnAccent:Coral,caught?Green:Paper);
    }else sticker(2,x+55,cy,86);
    label(active.rows[g.pick[k]].word,x+(w+88)/2,cy,39,gone?Muted:caught?Green:Ink,Title,0,w-133);
    if(!gone && g.phase==Study::GPlay)zone(x,y,w,h,Study::GPick+k);
  }
  void gameFishing() {
    auto &g=s.game;
    const auto &c=active.rows[g.ids[g.solved-(g.phase==Study::GAnswer)]];
    if(s.gameAudio())icon(Headset,80,157,Green,Base);
    else sticker(2,82,156,66);
    label(s.gameAudio()?"听一听，哪条小鱼听到了自己的名字？":"看右上角的中文，找出对应的小鱼。",124,158,27,Ink,Heavy,-1,611);
    if(!s.gameAudio() || g.hint>=0)label(c.zh,1227,158,26,Green,Heavy,1,454);
    gameSea(48,208,1184,359);
    for(int k=0;k<g.choices;++k){
      int x=g.choices==3&&k==2?370:81+(k%2)*579;
      gameFish(x,(g.choices==2?318:233)+(k/2)*170,535,135,k);
    }
    gameFooter();
  }
  void gameBeacon() {
    auto &g=s.game;
    bool answered=g.phase==Study::GAnswer;
    int step=g.solved-int(answered);
    const auto &c=active.rows[g.ids[step]];
    gameVoyage(48,126,1184,177,g.solved,g.count,BeaconRoute);
    bool hear=step==2&&s.gameAudio();
    bool zhOptions=(step%2==0);
    if(hear){
      icon(Audio,463,359,Green,Base);
      label("听单词，选释义",659,359,36,Ink,Heavy,0);
    }else label(zhOptions?c.word:c.zh,640,355,zhOptions?45:36,Ink,zhOptions?Title:Heavy,0,1100);
    for(int k=0;k<g.choices;++k){
      int x=g.choices==3&&k==2?350:48+(k%2)*602;
      int y=(g.choices==2?449:407)+(k/2)*89;
      auto &choice=active.rows[g.pick[k]];
      bool wrong=g.used&(1u<<k),right=answered&&k==g.answer;
      RGB bg=wrong?Keypad:right?Pale:g.hint==k?Amber:Paper;
      gamePanel(x,y,582,76,18,bg,right?Green:g.hint==k?Sun:wrong?Coral:Rule,3);
      label(zhOptions?choice.zh:choice.word,x+285,y+38,30,wrong?Muted:Ink,zhOptions?Heavy:Title,0,461);
      if(right||wrong)icon(right?Tick:Xmark,x+540,y+37,right?Green:Coral,bg);
      if(!answered && !wrong)zone(x,y,582,76,Study::GPick+k);
    }
    gameFooter();
  }
  void gameUI() {
    if(s.page==Island){gameIsland();return;}
    if(s.page==Games){gameMenu();return;}
    gameHeading();
    if(s.game.phase==Study::GDone)gameResults();
    else if(s.game.pairsGame())gameBoard();
    else if(s.game.kind==Study::GBoat)gameBoat();
    else if(s.game.kind==Study::GFish)gameFishing();
    else gameBeacon();
  }
