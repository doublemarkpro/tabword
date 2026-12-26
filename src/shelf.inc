  // Included in UI. The shelf and the unit picker use independent page cursors.
  void shelfPager(int page,int count){
    const bool more=(page+1)*PerPage<count;
    button(page?PrevList:0,48,589,185,84,"上一页",Left,page?1:4,27);
    snprintf(buf,sizeof buf,"%d / %d",page+1,(count+PerPage-1)/PerPage);
    label(buf,322,631,26,Muted,Heavy,0);
    button(more?NextList:0,410,589,185,84,"下一页",Next,more?1:4,27);
  }

  void shelfPlus(int x,int y,RGB c){
    rect(x-13,y-2,26,4,c,2);
    rect(x-2,y-13,4,26,c,2);
  }

  void shelf(){
    heading("生词本");
    const int count=s.total();
    rect(249,29,133,48,Pale,24);
    snprintf(buf,sizeof buf,"%d 词",count);
    label(buf,315,53,25,Green,Heavy,0,116);
    if(s.removed>=0 && s.removed<active.count){
      label("已移除",426,53,24,Muted);
      label(active.rows[s.removed].word,518,53,27,Ink,Title,-1,290);
      button(UndoRemove,825,17,151,72,"撤销",AgainIcon,1,25);
    } else {
      label(Titles[active.id],410,53,25,Muted);
    }
    rect(1000,16,232,74,Green,20);
    shelfPlus(1041,53,OnAccent);
    label("添加生词",1138,53,29,OnAccent,Heavy,0);
    zone(1000,16,232,74,AddWords);

    if(!count){
      tile(46,640,251);
      label("还没有生词",640,409,42,Ink,Heavy,0);
      label("从课本里挑几个词吧。答错的词也会自动加入。",640,480,27,Muted,Body,0);
      button(AddWords,476,543,328,88,"从课本选词",Book);
      return;
    }
    for(int k=0;k<PerPage;k++){
      const int i=s.savedAt(s.list*PerPage+k);
      if(i<0) break;
      const auto &c=active.rows[i];
      const int x=48+(k%2)*602,y=139+(k/2)*145;
      frame(x,y,582,127,18);
      image(c.image,x+14,y+14,99,99,12,Paper);
      label(c.word,x+132,y+42,34,Ink,Title,-1,327);
      int unitWidth=label(active.tab(c.unit),x+459,y+88,21,Green,Heavy,1,105);
      label(c.zh,x+132,y+88,25,Muted,Body,-1,315-unitWidth);
      zone(x,y,475,127,OpenCard+i);

      rect(x+475,y+23,2,81,Rule);
      dot(x+527,y+43,18,Amber);
      rect(x+517,y+41,20,4,Coral,2);
      label("移除",x+527,y+88,22,Coral,Heavy,0);
      zone(x+477,y,105,127,RemoveSaved+i);
    }
    shelfPager(s.list,count);
    button(StudyNow,837,589,395,84,"复习生词",AgainIcon);
  }

  void manageShelf(){
    heading("添加生词");
    const int unit=s.shelfUnit, n=active.lengths[unit];
    snprintf(buf,sizeof buf,"%s  ·  %s",Titles[active.id],active.names[unit]);
    label(buf,292,53,26,Muted,Body,-1,464);
    snprintf(buf,sizeof buf,"已收藏 %d 词",s.total());
    label(buf,967,53,25,Green,Heavy,1,195);
    button(FinishShelf,1000,16,232,74,"完成",Tick);
    // Equal-width tabs keep Welcome, the six units and the optional extra accessible.
    for(int u=0;u<active.lessons;u++){
      const int x=48+1196*u/active.lessons,w=48+1196*(u+1)/active.lessons-12-x;
      const bool selected=unit==u;
      if(selected) rect(x,124,w,65,Green,18);
      else frame(x,124,w,65,18);
      label(active.tab(u),x+w/2,156,26,selected?OnAccent:Ink,Heavy,0,w-17);
      zone(x,124,w,65,ShelfUnit+u);
    }
    for(int k=0;k<PerPage;k++){
      const int offset=s.shelfPage*PerPage+k;
      if(offset>=n)break;
      const int i=active.starts[unit]+offset;
      const auto &c=active.rows[i];
      const bool saved=s.p.rec[i].saved;
      const int x=48+(k%2)*602,y=209+(k/2)*119;
      const RGB bg=saved?Pale:Paper;
      frame(x,y,582,107,18,bg,saved?Green:Rule,saved?3:2);
      image(c.image,x+13,y+13,81,81,12,bg);
      label(c.word,x+114,y+33,32,Ink,Title,-1,354);
      label(c.zh,x+114,y+75,24,Muted,Body,-1,354);
      dot(x+525,y+53,29,saved?Green:Pale);
      if(saved) icon(Tick,x+525,y+53,OnAccent,Green);
      else shelfPlus(x+525,y+53,Green);
      zone(x,y,582,107,ToggleSaved+i);
    }
    shelfPager(s.shelfPage,n);
    label("点词卡添加，再点一次移除",1230,631,26,Muted,Body,1,576);
  }
