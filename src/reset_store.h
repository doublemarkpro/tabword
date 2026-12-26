// Included by the device adapter. This one-step undo exists only while the
// result panel is open. The user's manual 'm' backup is never used here.
struct ResetStore {
  struct Snapshot {
    isle::Progress p;
    isle::Word3 words[isle::Count];
    int profile,book;
    uint32_t layout;
    bool temporary;
    Snapshot():p(study.p),profile(study.profile),book(isle::active.id),
      layout(isle::active.layout),temporary(trial){
      memcpy(words,study.stats.words,sizeof words);
    }
    bool matches()const{
      return profile==study.profile && book==isle::active.id &&
             layout==isle::active.layout && temporary==trial;
    }
    // An unsuccessful undo can be retried. Do not rewind the calendar,
    // daily activity, goals or the clock if the result spans midnight.
    void exchange(){
      const auto old=study.p;study.p=p;p=old;
      for(int i=0;i<isle::Count;++i){
        const auto word=study.stats.words[i];
        study.stats.words[i]=words[i];words[i]=word;
      }
    }
  };
  Snapshot *point=nullptr;
  void discard(){delete point;point=nullptr;}
  bool store(){
    using namespace isle;
    const int who=study.profile;
    const char next=(history3.seq&1)?'b':'a';
    char temp[86],dest[86];
    History3::filename(dest,who,active.id,active.layout,next);
    // A power loss can leave an incomplete staging file. Only reuse a
    // verified checkpoint for this pupil and book, otherwise try the spare.
    char stage=0;
    for(char suffix:{'t','u'}){
      History3::filename(temp,who,active.id,active.layout,suffix);
      if(SD.exists(temp) && (!history3.read(who,suffix)||!SD.remove(temp)))continue;
      stage=suffix;
      break;
    }
    if(!stage)return false;
    if(!history3.save(stage)){
      if(SD.exists(temp))SD.remove(temp);
      return false;
    }
    if(SD.exists(dest) && (!history3.read(who,next)||
       history3.buf->generation>history3.seq||!SD.remove(dest)))return false;
    if(!SD.rename(temp,dest))return false;
    ++history3.seq;
    // The verified SD checkpoint wins on boot. Update the older fallback
    // only after commit, never as part of staging or error recovery.
    if(!who && nvs)lessonStored=progress.putBytes(progressKey,&study.p,sizeof study.p)==sizeof study.p;
    study.storage=nvs&&lessonStored&&!options.failed;
    return true;
  }
  bool commit(){
    using namespace isle;
    int a=study.confirm;
    bool undo=a==Study::UndoClear;
    if(study.page!=ProgressHub || !active.raw || study.daily.blocked())return false;
    if(undo){
      if(!study.undoOffered()||!point||!point->matches())return false;
    }else if(study.notice || a!=study.clearTarget || !study.canClear(a))return false;
    if(!trial){
      if(!nvs||!library.mounted||!familyFlushTime()||!history3.flush(true))return false;
      if(!history3.seq || history3.seq==UINT32_MAX ||
         !history3.read(study.profile,(history3.seq&1)?'a':'b')||
         history3.buf->generation!=history3.seq)return false;
    }
    if(undo)point->exchange();
    else{
      discard();
      point=new(std::nothrow) Snapshot;
      if(!point)return false;
      if(!study.clearLearning(a)){discard();return false;}
    }
    const bool ok=trial||store();
    if(!ok)point->exchange();
    if(ok==undo)discard();
    return ok;
  }
} resetStore;
