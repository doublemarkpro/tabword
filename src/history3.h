// Included by main.cpp in the device adapter. Each pupil and each edition
// keeps two rotating checkpoints on the card, separate from a manual restore point.
struct Checkpoint {
  uint32_t crc=0,magic=0x33444957,layout=0,generation=0;
  uint8_t slot=0,person=0,reserved[2]={};
  isle::Progress p;
  isle::Stats3 stats;
  uint32_t hash()const{return isle::Storage::crc(((const uint8_t*)this)+4,sizeof(*this)-4);}
  bool matches(int who,int book,uint32_t edition)const{
    if(crc!=hash()||magic!=0x33444957||person!=who||slot!=book||
       layout!=edition||stats.nExams>10||stats.target>20)return false;
    for(auto &w:stats.words)if(w.last[31] || w.readLevel>6 || w.spellLevel>6)return false;
    return true;
  }
  bool good(int who)const{
    return matches(who,isle::active.id,isle::active.layout)&&p.valid();
  }
  bool goodForOverview(int who,int book,const isle::BookOutline &outline)const{
    // Mirror Progress::valid() with the other book's bounds. No temporary
    // swap of active, even if an SD read yields to another task.
    if(!matches(who,book,outline.layout)||p.version!=isle::Version||p.unit>=outline.lessons||
       p.automatic>1||p.chinese>1||p.light<40||p.volume>200)return false;
    for(int u=0;u<outline.lessons;u++)
      if(p.cursor(false,u,book)>=outline.lengths[u]||p.cursor(true,u,book)>=outline.lengths[u])return false;
    for(auto &r:p.rec)if(r.level>4)return false;
    return true;
  }
};
struct History3 {
  uint32_t seq=0,last=0;
  bool pending=false;
  Checkpoint *buf=nullptr;
  char path[86]={};
  static void filename(char (&out)[86],int who,int slot,uint32_t layout,char suffix){
    snprintf(out,sizeof out,"/WordIsle/state/p%d-%s-%08lx-%c.sav",who,isle::BookIds[slot],
             (unsigned long)layout,suffix);
  }
  void overview()const{
    auto &lib=isle::library;
    for(auto &n:lib.studied)n=-1;
    if(trial||!lib.mounted)return;
    // Keep the live save buffer, generation and pending writes untouched.
    // At most two small reads per inactive volume, never the manual backup.
    Checkpoint *tmp=nullptr;
    const int who=study.profile;
    for(int i=0;i<isle::TotalBooks;i++){
      const auto &info=lib.outline[i];
      if((isle::active.raw&&i==isle::active.id)||lib.counts[i]<=0||
         lib.counts[i]>isle::Count||!info.lessons)continue;
      if(!tmp)tmp=(Checkpoint*)isle::Storage::allocate(sizeof(Checkpoint));
      if(!tmp)return;
      uint32_t best=0;
      bool hasCheckpoint=false;
      for(char suffix:{'a','b'}){
        char name[86];filename(name,who,i,info.layout,suffix);
        if(!SD.exists(name))continue;
        hasCheckpoint=true;
        File f=SD.open(name,FILE_READ);
        if(!f||f.size()!=sizeof(*tmp)||!isle::Storage::readAll(f,(uint8_t*)tmp,sizeof(*tmp))||
           tmp->generation<best||!tmp->goodForOverview(who,i,info))continue;
        best=tmp->generation;
        int seen=0;
        for(int j=0;j<lib.counts[i];j++)if(tmp->p.rec[j].seen)++seen;
        lib.studied[i]=seen;
      }
      // Only the first pupil can inherit progress from NVS. Leave that
      // count unknown until restoreLesson validates the matching book.
      if(!hasCheckpoint){
        if(who==0 && nvs){
          char key[16];
          snprintf(key,sizeof key,"%s%08lx",isle::BookIds[i],(unsigned long)info.layout);
          if(progress.isKey(key))continue;
        }
        lib.studied[i]=0;
      }
    }
    free(tmp);
  }
  bool open(int who,char suffix){
    if(!isle::library.mounted)return false;
    if(!buf)buf=(Checkpoint*)isle::Storage::allocate(sizeof(Checkpoint));
    if(!buf)return false;
    filename(path,who,isle::active.id,isle::active.layout,suffix);return true;
  }
  bool read(int who,char suffix){
    if(!open(who,suffix)||!SD.exists(path))return false;
    File f=SD.open(path,FILE_READ);
    return f&&f.size()==sizeof(*buf)&&isle::Storage::readAll(f,(uint8_t*)buf,sizeof(*buf))&&buf->good(who);
  }
  void take(){
    study.p=buf->p;study.stats=buf->stats;study.rollDay();
    applyOptions(options.value);
  }
  void load(){
    int who=study.profile;seq=0;pending=false;
    memset((void*)&study.stats,0,sizeof study.stats);
    study.stats.target=study.stats.reviewGoal=study.stats.dictGoal=10;study.stats.fixGoal=5;
    bool found=false;
    for(char suffix:{'a','b'})if(read(who,suffix)&&buf->generation>=seq){
      seq=buf->generation;take();found=true;
    }
    if(!found){
      for(int i=0;i<isle::active.count;i++){
        auto &w=study.stats.words[i];w.retry=study.p.rec[i].retry;
        w.readLevel=study.p.rec[i].level;
      }
      study.rollDay();queue();
    }
    study.rankPage=study.list=study.step=0;study.removed=-1;study.slow=false;
  }
  void queue(){if(!trial){pending=true;last=millis();}}
  bool save(char suffix){
    if(trial||!open(study.profile,suffix)||!isle::active.raw)return false;
    if(!SD.exists("/WordIsle/state")&&!SD.mkdir("/WordIsle/state"))return false;
    // Refuse to truncate an unrelated file in our destination.
    if(SD.exists(path)){
      File old=SD.open(path,FILE_READ);uint32_t h[2]={};
      if(!old||old.read((uint8_t*)h,sizeof h)!=sizeof h||h[1]!=0x33444957)return false;
    }
    buf->magic=0x33444957;buf->generation=seq+1;
    buf->layout=isle::active.layout;buf->slot=isle::active.id;buf->person=study.profile;
    buf->reserved[0]=buf->reserved[1]=0;
    buf->p=study.p;buf->stats=study.stats;buf->crc=buf->hash();
    auto expected=buf->crc;
    File f=SD.open(path,FILE_WRITE);
    if(!f||f.write((const uint8_t*)buf,sizeof *buf)!=sizeof *buf)return false;
    f.flush();f.close();
    return read(study.profile,suffix)&&buf->crc==expected;
  }
  bool flush(bool force=false){
    if(trial||!pending)return true;
    if(!force&&int32_t(millis()-last)<1100)return true;
    if(!save((seq&1)?'b':'a')){
      study.storage=false;last=millis()+4000;return false;
    }
    ++seq;pending=false;study.storage=nvs&&!options.failed;
    return true;
  }
} history3;
void saveLesson(){
  if(trial||!isle::active.raw)return;
  history3.queue();
  if(!study.profile && nvs)
    lessonStored=progress.putBytes(progressKey,&study.p,sizeof(study.p))==sizeof(study.p);
  study.storage=nvs&&lessonStored&&!options.failed;
}
