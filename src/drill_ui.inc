  // Practice pages share the unit tabs, bookshelf pager, icons and spelling key layout.
  void dTabs() {
    for(int u=0;u<active.lessons;u++){
      const int x=48+1196*u/active.lessons,w=48+1196*(u+1)/active.lessons-12-x;
      button(Study::DUnit+u,x,124,w,61,active.number(u),None,s.dMask&(1<<u)?0:1,25);
    }
  }
  void dOptions(int x,int y,const char *caption,int action,int selected,const char *a,const char *b,
                const char *c=nullptr,const char *d=nullptr,const char *e=nullptr,bool enabled=true) {
    int count=e?5:d?4:c?3:2;
    const char *labels[]={a,b,c,d,e};
    label(caption,x,y+31,25,enabled?Ink:Muted,Heavy,-1,101);
    for(int k=0;k<count;k++){
      int L=x+111+479*k/count,w=479*(k+1)/count-479*k/count-8;
      bool on=selected==k;
      if(enabled && on)frame(L,y,w,62,16,Pale,Green,2);
      else if(enabled)frame(L,y,w,62,16);
      else rect(L,y,w,62,on?Rule:Keypad,16);
      label(labels[k],L+w/2,y+31,24,enabled?(on?Green:Ink):Muted,on?Heavy:Body,0,w-10);
      if(enabled)zone(L,y,w,62,(action==Study::DHint || action==Study::DSlow ||
                          action==Study::DPaper)?(on?0:action):action+k);
    }
  }
  void dSetup() {
    bool exam=s.page==ExamHub;
    heading(exam?"单元考试":"自定义听写");
    snprintf(buf,sizeof buf,"%s  ·  可多选单元",Titles[active.id]);
    label(buf,342,53,24,Muted);
    if(exam) {
      snprintf(buf,sizeof buf,"最高分  %d",s.stats.bestExam);
      label(buf,1008,53,26,Green,Heavy,1);
    }
    button(Study::DAll,1030,19,202,68,s.dMask==s.dCountMask()?"取消全选":"全选本册",None,2,25);
    dTabs();
    if(exam){
      const char *title[]={"看词选义","听音选义","听音拼写"};
      const char *note[]={"看英文，选中文意思","听发音，选中文意思","听发音，拼出英文"};
      const Icon ico[]={Book,Audio,Key};
      int n=smaller(s.dAvailable(),s.dLimit());
      for(int j=0;j<3;j++) {
        int x=48+401*j;
        frame(x,216,382,225,22);
        dot(x+56,272,34,Pale);icon(ico[j],x+56,272,Green,Pale);
        label(title[j],x+111,272,31,Ink,Heavy);
        label(note[j],x+28,344,24,Muted);
        snprintf(buf,sizeof buf,"%d 题",(n+2-j)/3);
        label(buf,x+29,398,25,Green,Heavy);
      }
      dOptions(48,473,"题量",Study::DSize,s.dExamSize,"5","10","15","20","全部");
      label("随机出题，交卷后统一评分",1232,504,25,Green,Heavy,1);
    }else{
      dOptions(48,208,"选词",Study::DFilter,s.dFilter,"全部词","生词本","错词本");
      dOptions(48,282,"顺序",Study::DOrder,s.dOrder,"教材顺序","随机","易错优先");
      dOptions(48,356,"题型",Study::DPrompt,s.dPrompt,"听音拼写","看中写英","听英选中");
      dOptions(48,430,"题量",Study::DSize,s.dSize,"5","10","15","20","全部");
      dOptions(48,504,"答题",Study::DPaper,s.dPaper,"屏幕答题","纸笔听写");
      bool listen=s.dPrompt!=1;
      dOptions(650,208,"朗读",Study::DRepeat,s.dRepeat-1,"1 遍","2 遍","3 遍",nullptr,nullptr,listen);
      dOptions(650,282,"语速",Study::DSlow,s.dSlow,"常速","慢速",nullptr,nullptr,nullptr,listen);
      dOptions(650,356,"提示",Study::DHint,s.dHint,"无提示","允许提示",nullptr,nullptr,nullptr,!s.dPaper && s.dPrompt!=2);
      dOptions(650,430,"评分",Study::DFeedback,s.dImmediate,"统一评分","即时反馈",nullptr,nullptr,nullptr,!s.dPaper);
      dOptions(650,504,"倒计时",Study::DClock,s.dSeconds==5?0:s.dSeconds==8?1:2,"5 秒","8 秒","12 秒",nullptr,nullptr,s.dPaper);
    }
    int n=s.dAvailable();
    const bool muted=!s.dAudioOK() && (exam || s.dPrompt!=1);
    rect(48,589,1184,2,Rule);
    if(n){
      snprintf(buf,sizeof buf,"可选 %d 词    ·    本轮 %d 题",n,smaller(n,s.dLimit()));
      label(buf,48,628,28,Green,Heavy);
      const char *tip=exam?"独立完成，不使用提示。":s.dPaper?"倒计时后揭晓答案，自己核对对错。":
        s.dPrompt!=2 && s.dHint?"用过提示的词会列入待练。":"答错的词会自动加入生词本。";
      label(muted?"请先在设置中打开声音，检查耳机或扬声器。":tip,48,675,23,muted?Coral:Muted,Body,-1,785);
    }else label(s.dMask?"所选单元暂无匹配词，请切换选词范围":"请先选择单元",48,648,27,Muted);
    button(n && !muted?Study::DBegin:0,855,609,377,82,exam?"开始考试":"开始练习",Next,n && !muted?0:4);
  }
  void dLexicon() {
    heading("单词总览");
    const int u=s.dUnit,n=active.lengths[u];
    snprintf(buf,sizeof buf,"%s  ·  %s  ·  %d 词",Titles[active.id],active.names[u],n);
    label(buf,295,53,25,Muted,Body,-1,467);
    button(Study::DHide,789,18,210,70,s.dHidden?"显示中文":"隐藏中文",None,1,26);
    button(Study::DListen,1017,18,215,70,s.dAuto?"停止连读":"开始连读",Audio,s.dAuto?0:2,25);
    dTabs();
    for(int k=0;k<PerPage;k++){
      int off=s.dLeaf*PerPage+k;
      if(off>=n)break;
      int i=active.starts[u]+off,x=48+(k%2)*602,y=204+(k/2)*121;
      const auto &c=active.rows[i];
      bool on=i==s.dPlaying,saved=s.p.rec[i].saved;
      RGB bg=on?Pale:Paper;
      frame(x,y,582,109,18,bg,on?Green:Rule,on?3:2);
      icon(Audio,x+42,y+54,Green,bg);
      label(c.word,x+86,y+34,33,Ink,Title,-1,383);
      label(s.dHidden?c.ipa:c.zh,x+86,y+76,24,Muted,Body,-1,383);
      zone(x,y,483,109,Study::DPlay+i);
      rect(x+483,y+22,2,65,Rule);
      if(saved)dot(x+533,y+54,34,Amber);
      icon(Mark,x+533,y+54,saved?Coral:Ink,bg);
      zone(x+485,y,97,109,Study::DSave+i);
    }
    shelfPager(s.dLeaf,n);
    snprintf(buf,sizeof buf,"本单元自测  %d 题",smaller(n,s.dLimit()));
    button(Study::DBegin,854,589,378,84,buf,Next,0,26);
    label(s.dAudioOK()?"点单词听发音":"声音暂不可用",728,631,23,s.dAudioOK()?Muted:Coral,Body,0);
  }
  void dAnswer() {
    const auto &c=s.card();
    const bool paper=s.dWritten();
    int val=s.dVerdict[s.dAt];
    rect(48,142,1184,376,Pale,26);
    label(paper?"对照纸上的答案":val==1?"答对了！":val==3?"用过提示，再练一次":"再记一记",640,190,28,
          val==2?Coral:Green,Heavy,0);
    label(c.word,640,274,64,Ink,Title,0,1080);
    label(c.zh,640,353,34,Green,Heavy,0,1100);
    label(c.example,640,426,29,Ink,Body,0,1120);
    label(c.translation,640,473,24,Muted,Body,0,1120);
    button(Replay,48,578,214,91,"听发音",Audio,2,26);
    button(HearExample,278,578,211,91,"听例句",Audio,1,26);
    if(paper){
      button(DontKnow,647,578,277,91,"写错了",Xmark,1,28);
      button(Check,941,578,291,91,"写对了",Tick);
    }else button(Advance,869,578,363,91,s.dAt+1==s.dLen?"查看成绩":"下一题",Next);
  }
  void dWaiting() {
    rect(48,142,1184,372,Pale,28);
    label("请在纸上写出英文",640,198,32,Green,Heavy,0);
    if(s.dKind[s.dAt]==3)label(s.card().zh,640,285,44,Ink,Heavy,0,1060);
    else button(Replay,502,243,276,86,"再听一遍",Audio,1,30);
    snprintf(buf,sizeof buf,"%d 秒后揭晓",s.dLeft);
    sticker(25,640-width(buf,40,Heavy)/2-25,391,54);
    label(buf,671,391,40,Ink,Heavy,0);
    bar(268,447,744,s.dLeft,s.dSeconds,16);
    button(Reveal,464,575,352,93,"提前看答案",Next);
  }
  void dChoices() {
    if(s.dKind[s.dAt]==0)label(s.card().word,640,207,60,Ink,Title,0,1100);
    else button(Replay,491,158,298,92,"再听一遍",Audio,2,30);
    for(int k=0;k<4;k++){
      int x=48+(k%2)*602,y=301+(k/2)*145;
      frame(x,y,582,124,20);
      dot(x+61,y+62,31,Pale);
      char key[]={char('A'+k),0};
      label(key,x+61,y+62,27,Green,Heavy,0);
      label(active.rows[s.options[k]].zh,x+118,y+62,31,Ink,Heavy,-1,433);
      zone(x,y,582,124,Choice+k);
    }
    button(DontKnow,511,604,258,77,"还不会",None,1,26);
  }
  void dSpelling() {
    const auto &c=s.card();
    bool listen=s.dKind[s.dAt]==2;
    if(listen)button(Replay,48,126,230,75,"再听一遍",Audio,2,26);
    else label(c.zh,52,164,36,Green,Heavy,-1,668);
    if(s.dOrigin==DrillHub && s.dHint)button(Hint,751,126,237,75,"提示字母",Lamp,1,26);
    button(DontKnow,1005,126,227,75,"还不会",None,3,26);
    int n=int(strlen(c.word)),cell=smaller(76,1150/larger(1,n)),x=(1280-cell*n)/2,j=0;
    for(int i=0;i<n;i++,x+=cell){
      char ch=c.word[i];
      bool key=letter(ch) && i<s.stem;
      if(key){
        bool filled=j<s.typed;
        rect(x+5,298,cell-10,4,filled?Green:j==s.typed?Sun:Rule,2);
        ch=filled?(ch>='A'&&ch<='Z'?char(s.letters[j]-32):s.letters[j]):' ';
        ++j;
      }
      char show[]={ch,0};
      label(show,x+cell/2,255,key?56:40,key?Ink:Muted,Heavy,0,cell-6);
    }
    const char *hint=n>s.stem?"只拼前面的词，其余已填好":s.helped?"用过提示，本词会列入待练":
        s.dOrigin==ExamHub || !s.dImmediate?"完成全部题目后查看成绩":"拼好后点提交";
    label(hint,640,342,25,Muted,Body,0,1150);
    rect(0,377,1280,343,Keypad);
    const char *rows[]={"qwertyuiop","asdfghjkl","zxcvbnm"};
    for(int i=0;i<3;i++){
      int y=397+i*103,kx=i==0?26:i==1?88:195;
      for(auto k=rows[i];*k;k++,kx+=124){
        char h[]={*k,0};
        rect(kx,y+3,112,89,night?Shadow:0xcbd7d4,16);
        rect(kx,y,112,89,Paper,16);
        label(h,kx+56,y+42,42,Ink,Body,0);
        zone(kx-3,y-4,118,98,Letter+*k-'a');
      }
    }
    button(Erase,26,603,156,89,"",DeleteKey,4);
    bool ready=s.typed==s.need;
    button(ready?Check:0,1063,603,190,89,"提交",None,ready?0:4,32);
  }
  void dRun() {
    const char *name[]={"看词选义","听音选义","听音拼写","看中写英"};
    heading(s.dRedo?"错题重做":s.dOrigin==ExamHub?"单元考试":s.dOrigin==Lexicon?"单元自测":
            s.dWritten()?"纸笔听写":"自定义听写");
    label(name[s.dKind[s.dAt]],349,53,25,Green,Heavy);
    label(active.number(s.card().unit),527,53,24,Muted,Heavy);
    bar(733,47,304,s.dAt+1,s.dLen);
    snprintf(buf,sizeof buf,"%d / %d",s.dAt+1,s.dLen);
    label(buf,1223,53,26,Green,Heavy,1,165);
    if(s.dShown)dAnswer();
    else if(s.dWritten())dWaiting();
    else if(s.dKind[s.dAt]<2)dChoices();
    else dSpelling();
  }
  void dResults() {
    heading(s.dRedo?"重做结果":s.dOrigin==ExamHub?"考试成绩":s.dOrigin==Lexicon?"自测结果":"听写成绩");
    snprintf(buf,sizeof buf,"%d 分",s.dScore());
    label(buf,312,53,33,Green,Heavy);
    snprintf(buf,sizeof buf,"独立答对 %d / %d    ·    待练 %d 题",s.dCorrect,s.dLen,s.dLen-s.dCorrect);
    label(buf,497,53,25,Muted,Body,-1,484);
    if(s.dCorrect<s.dLen)button(Study::DDetails,994,18,238,70,s.dOnlyMissed?"查看全部":"只看待练",None,2,25);
    else label("全部答对了！",1230,53,27,Green,Heavy,1);
    for(int k=0;k<PerPage;k++){
      int j=s.dResultAt(s.dReport*PerPage+k);
      if(j<0)break;
      int i=s.dQueue[j],v=s.dVerdict[j];
      auto &c=active.rows[i];
      int x=48+k%2*602,y=139+k/2*145;
      frame(x,y,582,127,20);
      icon(Audio,x+42,y+64,Green,Paper);
      label(c.word,x+86,y+42,33,Ink,Title,-1,378);
      label(c.zh,x+86,y+88,24,Muted,Body,-1,378);
      rect(x+471,y+37,94,53,v==1?Pale:Amber,17);
      label(v==1?"答对":v==2?"答错":"用提示",x+518,y+64,22,v==1?Green:Coral,Heavy,0);
      zone(x,y,582,127,Study::DPlay+i);
    }
    shelfPager(s.dReport,s.dResultCount());
    if(s.dCorrect<s.dLen){
      button(Back,685,589,212,84,"返回",Left,1,26);
      button(Study::DRetry,914,589,318,84,"重做待练题",AgainIcon,0,26);
    }else button(Back,914,589,318,84,"完成",Tick);
  }
  void drillUI() {
    if(s.page==Lexicon)dLexicon();
    else if(s.page==DrillRun)dRun();
    else if(s.page==DrillResult)dResults();
    else dSetup();
  }
