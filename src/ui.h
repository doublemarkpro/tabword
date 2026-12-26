#pragma once
#include "paint.h"
#include "family_qr.h"
namespace isle {
struct UI:Paint {
  Study s;
  #include "stats_ui.inc"
  #include "reset_ui.inc"
  #include "drill_ui.inc"
  #include "game_ui.inc"
  #include "voice_ui.inc"
  char buf[200]={};
  static int percent(int n,int total){
    return total>0?(100*smaller(total,larger(0,n))+total/2)/total:0;
  }
  void bar(int x,int y,int w,int n,int total,int h=12,RGB surface=Automatic) {
    int r=h/2;
    // Partial redraws must blend the rounded rail against a clean surface.
    if(surface!=Automatic)rect(x,y,w,h,surface);
    // Use the current surface to keep unfilled rails visible on tinted cards.
    RGB edge=night?0x35505d:0xc3d6d0;
    RGB base=night?0x405e69:0xdee9e5;
    rect(x,y,w,h,edge,r);
    rect(x+1,y+1,w-2,h-2,Track,r-1,base);
    if(total<=0||n<=0)return;
    int extent=smaller(w,larger(2,(w*smaller(n,total)+total/2)/total));
    RGB top=night?0x77e8ca:0x19a692,bottom=night?0x45c7ac:0x0a847a;
    if(surface!=Automatic && extent<h && w>=h){
      // Fade in a circular cap until the fill is wide enough for a capsule.
      // A tall, narrow rect would reduce its radius and escape the rail.
      top=mix(Track,top,extent*256/h);
      bottom=mix(base,bottom,extent*256/h);
      extent=h;
    }
    rect(x,y,extent,h,top,r,bottom);
  }
  void studyButton(const char *text){
    constexpr int x=82,y=434,w=500,h=78;
    // A single, large pill under the progress rail. Hairline highlight and
    // a shallow coloured shadow preserve edge contrast on a 16-bit panel.
    rect(x-1,y+4,w+2,h+1,mix(Pale,Shadow,96),40);
    rect(x,y+3,w,h,Shadow,39);
    rect(x,y,w,h,night?0x8aebd2:0x0a776d,39,night?0x52c8b3:0x055e59);
    rect(x+1,y+1,w-2,h-2,night?0x78e2c8:0x108477,38,night?0x59d1b6:0x086a63);
    int size=32,cx=x+w/2,t=width(text,size,Heavy);
    label(text,cx-26,y+h/2-1,size,OnAccent,Heavy,0);
    icon(Next,cx+t/2+15,y+h/2,OnAccent,Green);
    zone(x,y,w,h,StudyNow);
  }
  void heading(const char *name,bool game=false) {
    icon(Left,62,53,Ink,Base); zone(12,6,96,94,Back);
    label(name,119,53,34,Ink,Heavy);
    rect(0,105,1280,2,Rule);
    if(game){
      bar(742,48,269,s.step+1,s.length);
      snprintf(buf,sizeof buf,"%02d / %02d",s.step+1,s.length);
      label(buf,1077,53,27,Green,Heavy,0);
      bool flag=s.p.rec[s.id()].saved;
      if(flag) dot(1200,53,40,Amber);
      icon(Mark,1200,53,flag?Coral:Ink,Base);
      if(s.phones)icon(Headset,678,53,Green,Base);
      zone(1148,4,106,98,Star);
    }
  }
  void dock(int x,int action,int art,const char* title,const char* sub,RGB bg,RGB edge){
    frame(x,565,380,113,23,bg,edge,2);
    tile(art,x+64,621);
    label(title,x+128,601,31,Ink,Heavy);
    label(sub,x+128,644,22,Muted,Body,-1,239);
    zone(x,565,380,113,action);
  }
  void home(){
    logo(73,53);label("词屿",113,53,37,Ink,Heavy);
    label("Word Isle",204,54,23,Green,Title,-1,119);
    button(LockScreen,344,15,74,76,"",LockIcon,1);
    button(Study::OpenCenter,431,17,202,72,"学习中心",CenterIcon,2,27);
    button(BookList,937,17,208,72,"切换教材",Book,2,25);
    button(Settings,1160,14,84,78,"",Gear,3);
    if(s.phones)icon(Headset,657,53,Green,Base);
    int pending=s.total(true);
    if(pending){
      snprintf(buf,sizeof buf,"待复习  %d",pending);
      button(ReviewNow,681,18,240,70,buf,AgainIcon,2,26);
    }
    rect(0,105,1280,2,Rule);
    int u=s.p.unit, n=s.seen(u);
    rect(48,144,1184,396,Pale,25);
    image(cover,616,144,616,396,25,Base,true);
    bookCover(active.id,82,168,0xb8d4c8);
    snprintf(buf,sizeof buf,"主题词库  ·  %s",Titles[active.id]);
    label(buf,239,195,26,Green,Heavy,-1,350);
    label(active.number(u),238,248,32,Green,Title);
    label(active.names[u],236,308,49,Ink,Heavy,-1,354);
    zone(70,158,527,204,BookList);
    snprintf(buf,sizeof buf,"本单元已学  %d / %d 词",n,active.lengths[u]);
    label(buf,84,376,24,Muted,Body,-1,373);
    snprintf(buf,sizeof buf,"%d%%",percent(n,active.lengths[u]));
    label(buf,580,375,25,Green,Heavy,1);
    bar(82,400,500,n,active.lengths[u],14);
    studyButton(s.p.cursor(false,u)?"继续学习":n==active.lengths[u]?"再学一轮":"开始学习");
    int count=s.total();
    if(count)snprintf(buf,sizeof buf,"已收藏 %d 词",count);
    dock(48,Favorites,30,"生词本",count?buf:"收藏和错词",night?0x322f2b:0xfff1db,night?0x544b40:0xf1dfc2);
    snprintf(buf,sizeof buf,"%s  ·  听音拼写",active.number(u));
    dock(450,Practice,31,"听写练习",buf,night?0x162f40:0xe4f2f4,night?0x2d4c5b:0xcbe3e7);
    dock(852,UnitList,44,"课本单元","查看全册进度",night?0x1a342f:0xe6f2e6,night?0x35504a:0xcddfce);
    if(!s.storage || !s.audio || !s.playbackVolume() || s.routeFault)
      label(!s.storage?"进度暂未保存":!s.audio||s.routeFault?"音频暂不可用":"已静音，请在设置中调高音量",640,697,21,Coral,Body,0);
  }
  void units(){
    heading("课本单元");
    int total=0;for(int i=0;i<active.lessons;i++)total+=s.seen(i);
    snprintf(buf,sizeof buf,"全册  %d / %d",total,active.count);
    label(buf,333,54,24,Muted,Body);
    label(Titles[active.id],973,53,26,Green,Heavy,1);
    button(BookList,1000,15,234,76,"切换教材",Book,2,26);
    for(int u=0;u<active.lessons;u++){
      int cols=active.lessons>6?4:active.lessons>4?3:2,w=(1186-21*(cols-1))/cols;
      int x=47+(u%cols)*(w+21),y=145+(u/cols)*275;
      bool on=s.p.unit==u;
      frame(x,y,w,245,22,on?Pale:Paper,on?Green:Rule,on?3:2);
      label(active.number(u),x+22,y+46,28,Green,Title);
      if(cols==2){
        const int art[4][2]={{21,20},{29,26},{1,31},{28,17}};
        if(u<2)sticker(art[active.id][u],x+w-88,y+91,82);
        else tile(16+u,x+w-88,y+91);
      }else tile(16+u,x+w-60,y+56);
      label(active.names[u],x+22,y+(cols==2?105:123),cols==2?38:32,Ink,Heavy,-1,cols==2?w-168:w-42);
      int n=s.seen(u);
      snprintf(buf,sizeof buf,"已学 %d / %d",n,active.lengths[u]);
      bool complete=n==active.lengths[u];
      if(complete)icon(Tick,x+37,y+172,Green,on?Pale:Paper);
      label(buf,x+(complete?60:22),y+172,23,Muted,Body,-1,w-(complete?60:22)-97);
      snprintf(buf,sizeof buf,"%d%%",percent(n,active.lengths[u]));
      label(buf,x+w-22,y+172,23,n?Green:Muted,Heavy,1);
      bar(x+22,y+201,w-44,n,active.lengths[u]);
      zone(x,y,w,245,Pick+u);
    }
  }
  void loadingBook(int slot,int percent){
    theme(s.dark);
    if(!percent){
      frame(308,224,664,272,32,Paper,Green,3);
      icon(Book,393,299,Green,Paper);
      label(Titles[slot],441,299,38,Ink,Heavy);
    }
    rect(339,351,602,110,Paper);
    const char *status=percent==100?"准备就绪":percent>=98?"正在恢复进度":percent>=95?"正在校验教材":"正在读取教材";
    label(status,365,379,26,Muted,Body);
    snprintf(buf,sizeof buf,"%d%%",percent);
    label(buf,913,379,28,Green,Heavy,1);
    bar(365,423,548,percent,100,16);
  }
  void checkMeter(int pct,const char *caption="正在检查教材"){
    theme(s.dark);rect(0,0,1280,720,Base);
    frame(248,158,784,404,38,Paper,Rule);
    sticker(27,640,251,128);
    label(caption,640,349,37,Ink,Heavy,0);
    pct=smaller(100,larger(0,pct));
    bar(327,440,456,pct,100,20);
    snprintf(buf,sizeof buf,"%d%%",pct);
    label(buf,948,448,44,Green,Heavy,1);
  }
  void books(){
    heading("切换教材");
    label("词屿  ·  英语主题词库",440,54,25,Green,Heavy);
    button(RefreshBooks,994,15,241,76,"重新读卡",AgainIcon,2,25);
    for(int spot=0;spot<TotalBooks;spot++){
      const int i=spot,x=48+(spot%2)*602,y=144+(spot/2)*239;
      bool selected=active.id==i,found=library.counts[i]>0;
      RGB bg=selected?Pale:Paper;
      frame(x,y,582,216,24,bg,selected?Green:Rule,selected?3:2);
      bookCover(i,x+23,y+18,selected?0xbcd6c9:0xe1e2d8);
      label(Titles[i],x+182,y+61,38,found?Ink:Muted,Heavy);
      if(selected){dot(x+524,y+62,27,Green);icon(Tick,x+524,y+62,Paper,Green);}
      int learned=library.studied[i];
      if(selected && active.raw){
        learned=0;
        for(int j=0;j<active.count;j++)learned+=s.p.rec[j].seen;
      }
      if(found && learned>=0)snprintf(buf,sizeof buf,"已学  %d / %d 词",learned,library.counts[i]);
      else if(found)snprintf(buf,sizeof buf,"%d 词  ·  SD 卡",library.counts[i]);
      else snprintf(buf,sizeof buf,"%s",library.failed==i?"校验失败，请重新同步":"等待同步教材");
      label(buf,x+182,y+111,25,Muted,Body);
      if(found && learned>=0){
        bar(x+182,y+154,235,learned,library.counts[i],17);
        snprintf(buf,sizeof buf,"%d%%",percent(learned,library.counts[i]));
        label(buf,x+553,y+161,42,Green,Heavy,1);
      }else label(selected?"正在学习":found?"查看单元":"请检查存储卡",x+182,y+164,24,found?Green:Coral,Heavy);
      if(found)zone(x,y,582,216,ChooseBook+i);
    }
    label(library.mounted?"每册单独保存学习进度、生词和复习记录。":"未读取到 SD 卡，请重新读卡。",640,654,26,library.mounted?Muted:Coral,Body,0);
  }
  // The driver can repaint only this 348 x 60 rectangle on a +/- tap.
  void level(int index){
    int y=index?281:181;
    int n=index?int(s.p.light)-40:s.playbackVolume();
    int upper=index?200:s.phones?Study::PhonesMax:200;
    rect(750,y-30,348,60,Paper);
    bar(771,y-7,217,n,upper,14);
    snprintf(buf,sizeof buf,"%d%%",percent(n,upper));
    label(buf,1046,y,26,Green,Heavy,0);
  }
  void toggle(int id,int y,bool on) {
    label(on?"已开启":"已关闭",1051,y,26,on?Green:Muted,Heavy,1);
    rect(1080,y-27,110,54,on?Accent:Track,27);
    int cx=on?1163:1107;
    dot(cx,y+1,23,on?mix(Accent,Shadow,115):Rule);
    dot(cx,y,21,0xfffefb);
    zone(825,y-42,378,84,id);
  }
  void lockMeter(){
    bar(472,577,336,s.guard.percent,100,12,Paper);
  }
  void lockPage(){
    frame(212,53,856,614,42,Paper,Rule);
    sticker(40,640,206,198);
    sticker(33,731,265,54);
    label("屏幕已锁定",640,350,43,Ink,Heavy,0);
    label("按住下方按钮 1.5 秒解锁",640,410,27,Muted,Body,0);
    button(UnlockScreen,TouchLock::X,TouchLock::Y,TouchLock::W,TouchLock::H,"长按解锁",UnlockIcon,2,33);
    lockMeter();
  }
  void orientationPage(){
    heading("屏幕方向");
    label("词屿  3.2.2",1224,53,25,Green,Heavy,1);
    label(s.rotated?"当前方向  ·  旋转 180°":"当前方向  ·  默认方向",640,146,28,Muted,Heavy,0);
    for(int i=0;i<2;i++){
      int cx=i?944:336;
      bool chosen=s.rotateNext==bool(i);
      frame(cx-286,199,572,309,27,chosen?Pale:Paper,chosen?Green:Rule,chosen?4:2);
      if(chosen)icon(Tick,cx+230,249,Green,Pale);
      // Reuse the island art. The two small screens mirror the actual stand positions.
      frame(cx-133,241,266,158,19,Paper,Ink,6);
      sticker(5,cx-36,320,108);
      sticker(1,cx+56,338,66);
      if(i){
        constexpr int halfWidth=112, halfHeight=60;
        for(int y=0;y<halfHeight;y++)for(int x=-halfWidth;x<halfWidth;x++){
          auto &a=pixels[(320-halfHeight+y)*1280+cx+x];
          auto &b=pixels[(320+halfHeight-1-y)*1280+cx-1-x];
          auto tmp=a;a=b;b=tmp;
        }
      }
      label(i?"旋转 180°":"默认方向",cx,453,33,chosen?Green:Ink,Heavy,0);
      zone(cx-286,199,572,309,i?Inverted:Upright);
    }
    const bool failed=s.orientationNote==2;
    const char *next=s.rotateNext?"旋转 180°":"默认方向";
    snprintf(buf,sizeof buf,failed?"保存失败  ·  下次启动仍为%s":
             s.orientationNote==1?"已保存  ·  下次启动使用%s":"下次启动  ·  %s",next);
    label(buf,640,579,31,failed?Coral:Green,Heavy,0);
    label(failed?"请重新选择方向，或检查设备存储。":"点选即保存。重启或复位后，屏幕和触摸方向一起切换。",640,642,25,Muted,Body,0);
  }
  void settings(){
    heading("学习设置");
    button(LockScreen,344,17,174,72,"锁屏",LockIcon,1,26);
    button(RestartAudio,541,17,211,72,"恢复声音",Audio,1,26);
    button(Study::ManageProgress,775,17,222,72,"管理进度",Book,1,26);
    button(Orientation,1018,17,214,72,"屏幕方向",AgainIcon,s.rotateNext!=s.rotated?2:1,26);
    frame(48,130,1184,502,25);
    const char *names[]={s.phones?"耳机音量":"播放音量","屏幕亮度","深色模式","进入词卡自动朗读","认词题型"};
    for(int i=0;i<5;i++){
      int y=181+i*100;
      label(names[i],88,y,30,Ink,Heavy);
      if(i==0){
        icon(s.phones?Headset:Audio,307,y,Green,Paper);
        label(s.routeFault?"检测异常":s.routeWaiting?"正在切换":s.phones?"有线耳机":"内置扬声器",345,y,24,Muted,Body);
      }
      if(i<2) {
        for(int side=0;side<2;++side){
          int cx=side?1149:698;
          dot(cx,y,37,night?Track:Pale);sticker(side?38:39,cx,y,62);
          zone(cx-45,y-44,90,88,side?(i?Brighter:VolumeUp):(i?Dimmer:VolumeDown));
        }
        level(i);
      } else if(i==2 || i==3) toggle(i==2?FlipDark:FlipAuto,y,i==2?s.dark:s.p.automatic);
      else button(ChangeType,827,y-34,366,68,s.p.chinese?"只选中文释义":"图片与中文释义",None,2,27);
      if(i<4)rect(86,y+49,1108,2,Rule);
    }
    label(s.today?"复习间隔为 1、3、7、14、30 天。答错的词可以立即复习。":"时钟未设置，先复习错词和提示过的词。",640,659,23,Muted,Body,0);
    label("教材同步练习  ·  仅供学习使用  ·  部分图卡和语音来自词光 Word Atlas",640,694,21,Muted,Body,0);
  }
  #include "shelf.inc"
  void quiz(){
    auto &c=s.card();
    heading(s.picture?"看词选图":"看词选义",true);
    icon(Book,72,202,Green,Base);
    label(s.picture?"选出对应的图片":"选出正确的中文释义",105,202,29,Green,Heavy);
    label(c.word,51,295,82,Ink,Title,-1,450);
    label(c.ipa,54,382,35,Muted,Body,-1,438);
    button(Replay,54,438,294,89,"听发音",Audio);
    button(DontKnow,54,548,294,89,"我不认识",UnknownIcon,1);
    for(int k=0;k<4;k++){
      auto &a=active.rows[s.options[k]];
      char letterName[]={char('A'+k),0};
      if(s.picture) {
        int x=530+(k%2)*362,y=141+(k/2)*278;
        frame(x,y,342,258,23);
        image(a.image,x+46,y+4,250,250,18,Paper);
        dot(x+35,y+36,24,Base);label(letterName,x+35,y+36,24,Ink,Heavy,0);
        zone(x,y,342,258,Choice+k);
      } else {
        int x=535,y=142+k*141;
        frame(x,y,696,121,22);
        const RGB choiceFill[4]={0xdceee5,0xffead2,0xe1effa,0xece5f4};
        dot(x+67,y+61,32,night?mix(Paper,choiceFill[k],28):choiceFill[k]);label(letterName,x+67,y+61,27,Green,Heavy,0);
        label(a.zh,x+127,y+61,34,Ink,Heavy,-1,537);
        zone(x,y,696,121,Choice+k);
      }
    }
  }
  void example(const Card &c) {
    const char *str=c.example;
    char target[40], row[64];
    snprintf(target,sizeof target,"%s",c.word);
    if(char *suffix=strstr(target," sb.")) *suffix=0;
    if(char *suffix=strstr(target," sth.")) *suffix=0;
    if(char *suffix=strstr(target," sb /")) *suffix=0;
    if(char *suffix=strstr(target," / ")) *suffix=0;
    if(char *suffix=strstr(target,"...")) *suffix=0;
    if(!strcmp(target,"on one's own"))snprintf(target,sizeof target,"on my own");
    int len=int(strlen(target)), at=-1;
    for(int i=0;str[i];i++){
      if(i && letter(str[i-1]))continue;
      int j=0;while(j<len && lower(str[i+j])==lower(target[j]))++j;
      if(j==len && !letter(str[i+j])){at=i;break;}
    }
    int n=int(strlen(str)),split=n;
    if(width(str,33,Heavy)>574){
      int best=0;
      for(int i=1;i<n;++i)if(str[i]==' '){
        memcpy(row,str,i);row[i]=0;
        int score=larger(width(row,33,Heavy),width(str+i+1,33,Heavy));
        if(!best || score<best){split=i;best=score;}
      }
    }
    for(int k=0;k<=(split!=n);k++) {
      int start=k?split+1:0,end=k?n:split;
      memcpy(row,str+start,end-start);row[end-start]=0;
      int sz=33;while(width(row,sz,Heavy)>573 && sz>20)--sz;
      int x=640,y=(split==n?448:422+k*47);
      for(int i=start;i<end;i++){
        char b[]={str[i],0};
        x+=label(b,x,y,sz,at>=0 && i>=at && i<at+len?Green:Ink,Heavy);
      }
    }
  }
  void detail(){
    const auto &c=s.card();
    heading("词义与例句",true);
    frame(45,135,534,432,28,Paper,Rule,2);
    image(c.image,100,139,424,424,24,Paper);
    int right=1230;
    label(c.word,639,187,70,Ink,Title,-1,481);
    button(Replay,1145,147,85,84,"",Audio,2);
    label(c.ipa,641,264,33,Muted,Body,-1,574);
    int dx=label(c.pos,641,333,31,Green,Heavy);
    label(c.zh,655+dx,332,40,Ink,Heavy,-1,560-dx);
    rect(641,386,586,2,Rule);
    rect(641,385,61,5,0xe8a453,2);
    example(c);
    label(c.translation,640,526,28,Muted,Body,-1,579);
    if(s.picked!=-2){
      bool ok=s.picked==s.answer;
      int y=519;
      rect(67,y-28,ok?170:254,57,Paper,28);
      icon(ok?Tick:Mark,98,y,ok?Green:Coral,Paper);
      label(ok?"选对了":s.p.rec[s.id()].saved?"已加入生词本":"再记一记",124,y,25,ok?Green:Coral,Heavy);
    }
    button(TrackVoice,45,587,534,88,"跟读练习",SpeakIcon,2,31);
    button(HearExample,640,587,188,88,"听例句",Audio,1,27);
    button(ToSpell,841,587,200,88,"听音拼写",None,0,27);
    bool back=s.mode==Browse||s.mode==BrowseError;
    button(Advance,1054,587,right-1054,88,back?"返回":s.step+1==s.length?"完成":"下一词",back?Left:Next,back?1:2,25);
  }
  void spell(){
    const auto &c=s.card();
    heading("听音拼写",true);
    if(s.mode==Dictate){
      snprintf(buf,sizeof buf,"%s  ·  %s",active.number(s.p.unit),active.names[s.p.unit]);
      label(buf,298,54,24,Green,Heavy,-1,338);
    }
    int v=s.verdict;
    button(Replay,373,122,214,84,"听发音",Audio,2);
    if(v==0) {
      button(Hint,608,122,252,84,"给个提示",Lamp,1);
      button(Reveal,993,128,228,72,"看答案",None,3,26);
    } else {
      const RGB fill=v<0?(night?0x422e2c:0xffeee1):Pale;
      rect(608,122,252,84,fill,22);
      icon(v<0?Xmark:Tick,662,164,v<0?Coral:Green,fill);
      label(v<0?"再练一遍":"拼写正确",756,164,28,v<0?Coral:Green,Heavy,0,142);
      if(v<0)button(Advance,996,129,225,70,"先跳过",Next,3,26);
    }
    int n=int(strlen(c.word)),cell=smaller(76,1150/n),x=(1280-cell*n)/2,j=0;
    for(int i=0;i<n;i++,x+=cell){
      char ch=c.word[i]; bool key=letter(ch) && i<s.stem;
      bool filled=key && j<s.typed;
      bool wrong=v<0 && key && (!filled || s.letters[j]!=s.expect[j]);
      if(key){
        rect(x+5,298,cell-10,4,wrong?Coral:filled?Green:j==s.typed?Sun:Rule,2);
        ch=filled?(ch>='A'&&ch<='Z'?char(s.letters[j]-32):s.letters[j]):' ';
        ++j;
      }
      char show[]={ch,0};
      label(show,x+cell/2,255,key?56:40,wrong?Coral:key?Ink:Muted,Heavy,0,cell-6);
    }
    if(v<0) snprintf(buf,sizeof buf,"正确拼写   %s    ·    %s",c.word,s.p.rec[s.id()].saved?"已加入生词本":"再试一次");
    else if(v>0) snprintf(buf,sizeof buf,"拼对了！    %s",c.zh);
    else snprintf(buf,sizeof buf,"%s%s",c.zh,n>s.stem?"    ·    只拼前面的词，其余已填好":"");
    label(buf,640,342,27,v<0?Coral:v?Green:Muted,v?Heavy:Body,0,1180);
    rect(0,377,1280,343,Keypad);
    const char *rows[]={"qwertyuiop","asdfghjkl","zxcvbnm"};
    for(int i=0;i<3;i++){
      int y=397+i*103,x=i==0?26:i==1?88:195;
      for(auto k=rows[i];*k;k++,x+=124){
        char h[]={*k,0};
        rect(x,y+3,112,89,night?Shadow:0xcbd7d4,16);rect(x,y,112,89,Paper,16);
        label(h,x+56,y+42,42,Ink,Body,0);
        if(!v) zone(x-3,y-4,118,98,Letter+*k-'a');
      }
    }
    button(v?0:Erase,26,603,156,89,"",DeleteKey,v?4:1);
    bool ready=s.typed==s.need;
    if(v) {
      const char *next=s.mode==BrowseError?"回错词本":s.mode==Browse?"回到生词本":s.step+1<s.length?"下一词":"完成";
      button(v<0?Again:Advance,1063,603,190,89,v<0?"再拼一次":next,None,0,29);
    }
    else button(ready?Check:0,1063,603,190,89,"核对",None,ready?0:4,32);
  }
  void done(){
    heading("本轮小结");
    rect(48,145,1184,385,Pale,25);
    tile(45,640,224);
    label(s.wins==s.length?"全部答对了！":"这一轮完成了！",640,335,46,Ink,Heavy,0);
    snprintf(buf,sizeof buf,"本轮 %d 词    ·    独立答对 %d 词    ·    需要复习 %d 词",s.length,s.wins,s.length-s.wins);
    label(buf,640,404,31,Green,Heavy,0);
    label("错词会自动收藏。复习答对后，可以点书签移出生词本。",640,470,25,Muted,Body,0);
    button(Back,48,578,356,98,s.mode==ErrorsRound?"回错词本":s.mode==Saved?"回到生词本":"返回首页",Left,1);
    if(s.total(true))button(ReviewNow,425,578,380,98,"复习待练词",AgainIcon,1);
    if(s.mode!=ErrorsRound && (s.mode!=Due || s.total(true))) {
      bool end=(s.mode==Course && !s.p.cursor(false,s.p.unit)) || (s.mode==Dictate && !s.p.cursor(true,s.p.unit));
      button(More,826,578,406,98,end?"选择单元":"再来一组",Next);
    }
  }
  void render(){
    theme(s.dark);
    nh=0;
    rect(0,0,1280,720,Base);
    switch(s.page) {
      case Center:center();break;
      case Plan:plan();break;
      case Errors:errors();break;
      case Report:report();break;
      case Profiles:profiles();break;
      case ProgressHub:progressHub();break;
      case Island:case Games:case GamePlay:gameUI();break;
      case VoiceLab:case FamilyLink:voiceUI();break;
      case Lexicon:case DrillHub:case DrillRun:case DrillResult:case ExamHub:drillUI();break;
      case NoCard:missingCard();break;
      case Rest:restScreen();break;
      case Locked:lockPage();break;
      case Home:home();break;
      case Books:books();break;
      case Units:units();break;
      case Options:settings();break;
      case OrientationPage:orientationPage();break;
      case Shelf:shelf();break;
      case ManageShelf:manageShelf();break;
      case Quiz:quiz();break;
      case Detail:detail();break;
      case Spell:spell();break;
      case Done:done();break;
    }
  }
};
}
