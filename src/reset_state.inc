  // Drill/lesson cursors and per-word state are separable by lesson.
  // Stars, activity, scores and learning limits are historical aggregates.
  enum { ManageProgress=1500, ClearBook, UndoClear, ClearUnit=1510 };
  Page progressOrigin=Options;
  int clearTarget=0;
  bool clearScope(int a)const{
    return a==ClearBook||(a>=ClearUnit&&a<ClearUnit+active.lessons);
  }
  bool canClear(int a)const{
    if(!clearScope(a))return false;
    const int start=a==ClearBook?0:a-ClearUnit;
    const int end=a==ClearBook?active.lessons:start+1;
    for(int u=start;u<end;u++){
      if(p.cursor(false,u)||p.cursor(true,u))return true;
      for(int i=active.starts[u];i<active.starts[u]+active.lengths[u];i++){
        const auto &r=p.rec[i]; const auto &w=stats.words[i];
        if(r.seen||r.level||r.due||r.retry||w.retry||w.readLevel||w.spellLevel||
           w.errors||w.spelling||w.meaning||w.clean||w.last[0])return true;
      }
    }
    return false;
  }
  bool clearLearning(int a){
    if(!canClear(a))return false;
    const int start=a==ClearBook?0:a-ClearUnit;
    const int end=a==ClearBook?active.lessons:start+1;
    for(int u=start;u<end;u++){
      p.setCursor(false,u,0);
      p.setCursor(true,u,0);
      for(int i=active.starts[u];i<active.starts[u]+active.lengths[u];i++){
        const bool bookmarked=p.rec[i].saved;
        p.rec[i]=Record{};p.rec[i].saved=bookmarked;
        stats.words[i]=Word3{};
      }
    }
    if(a==ClearBook)p.unit=0;
    return true;
  }
  bool undoOffered()const{
    return page==ProgressHub && confirm==UndoClear && (notice==3||notice==6);
  }
  void finishClear(int a,bool ok){
    const bool undo=a==UndoClear;
    notice=ok?(undo?4:3):(undo?6:5);
    confirm=(ok!=undo)?UndoClear:0;
    if(ok){rankPage=list=step=0;removed=-1;}
  }
  void progressTap(int a){
    if(a==Back || a==ResetConfirmation){
      if(a==Back && !confirm && !notice)page=progressOrigin;
      confirm=notice=clearTarget=0;
      return;
    }
    if(!confirm && !notice && canClear(a))clearTarget=confirm=a;
  }
