  void progressHub(){
    heading("管理学习进度");
    const int count=active.lessons;
    const bool selecting=!s.confirm&&!s.notice;
    const int target=s.clearTarget;
    const bool whole=target==Study::ClearBook;
    const int u=target-Study::ClearUnit;
    const bool canBook=s.canClear(Study::ClearBook);
    snprintf(buf,sizeof buf,"学员 %d   ·   %s",s.profile+1,Titles[active.id]);
    label(buf,1224,53,26,Green,Heavy,1);
    int all=0;
    for(int i=0;i<count;i++)all+=s.seen(i);
    frame(48,134,337,416,25,whole?Pale:Paper,whole?Green:Rule,whole?3:2);
    bookCover(active.id,152,160,night?Shadow:Rule);
    snprintf(buf,sizeof buf,"全册已学  %d / %d 词",all,active.count);
    label(buf,216,382,26,Ink,Heavy,0,299);
    button(selecting&&canBook?Study::ClearBook:0,77,426,278,85,"清除整册进度",None,canBook&&(selecting||whole)?2:4,27);
    const int pitch=428/((count+1)/2),h=pitch-12;
    for(int i=0;i<count;++i){
      const int x=412+(i%2)*416,y=134+(i/2)*pitch;
      const int a=Study::ClearUnit+i,n=s.seen(i);
      const bool enabled=s.canClear(a),chosen=target==a;
      frame(x,y,400,h,19,chosen?Pale:Paper,chosen?Green:Rule,chosen?3:2);
      int cy=y+h/2;
      if(h>85){
        label(active.number(i),x+21,cy-22,25,enabled||chosen?Green:Muted,Heavy);
        label(active.names[i],x+21,cy+17,27,enabled||chosen?Ink:Muted,Heavy,-1,247);
      }else{
        label(active.tab(i),x+19,cy,25,enabled||chosen?Green:Muted,Heavy);
        label(active.names[i],x+92,cy,24,enabled||chosen?Ink:Muted,Heavy,-1,190);
      }
      snprintf(buf,sizeof buf,"%d / %d",n,active.lengths[i]);
      label(buf,x+379,cy,25,enabled||chosen?Green:Muted,Heavy,1,100);
      if(selecting && enabled)zone(x,y,400,h,a);
    }
    if(selecting){
      label(canBook?"点选有进度的单元，或选择清除整册进度。":"本册还没有学习进度。",640,609,29,Ink,Heavy,0);
      label("保留生词本、星星、学习历史和考试成绩。",640,660,24,Muted,Body,0);
      return;
    }
    const bool error=s.notice==5||s.notice==6;
    frame(48,576,1180,116,23,error||!s.notice?Amber:Pale,Rule);
    if(!s.notice){
      snprintf(buf,sizeof buf,"清除学员 %d 的%s%s%s进度？",s.profile+1,Titles[active.id],
               whole?"":" · ",whole?"全册":active.number(u));
      label(buf,74,611,27,Ink,Heavy,-1,634);
      label("重置认读、听写、错题和复习。保留生词本与历史成绩。",74,657,23,Ink,Body,-1,640);
      button(Study::ResetConfirmation,731,593,195,82,"取消",None,1,27);
      rect(947,593,254,82,night?0xffab8c:0xb33821,20);
      label("确认清除",1074,634,29,night?0x3d1d18:0xffffff,Heavy,0);
      zone(947,593,254,82,ConfirmProfile);
    }else{
      const char *title=s.notice==3?"已清除所选进度":s.notice==4?"已撤销清除，学习进度已恢复":
                        s.notice==6?"撤销失败，请检查存储卡后重试":"清除失败，进度已保留";
      label(title,74,611,28,error?Coral:Green,Heavy,-1,640);
      label(s.undoOffered()?"离开此页前可以撤销本次清除。":error?"请检查存储卡后再试。":"生词本和历史成绩已保留。",74,657,24,Ink,Body);
      if(s.undoOffered())button(ConfirmProfile,731,593,195,82,"撤销",AgainIcon,1,27);
      button(Study::ResetConfirmation,947,593,254,82,"完成",None,0,28);
    }
  }
