// Optional end-to-end smoke test. Provide Playwright and CHROME_PATH if needed.
const {chromium}=require('playwright');
const fs=require('node:fs');
const crypto=require('node:crypto');
const path=require('node:path');
const {pathToFileURL}=require('node:url');
const assert=require('node:assert/strict');
process.chdir(path.resolve(__dirname,'../..'));
const {readBook,ids}=require('./books.cjs');
const books=ids.map(readBook);
function checkEmbeddedBooks(){
  // Public gallery captures must use the four project samples.
  assert.deepEqual(books.map(b=>b.title),['动物朋友','美味餐桌','城市出行','校园生活']);
  for(const b of books){
    assert.equal(b.cards,12);
    assert.deepEqual(b.units,[6,6]);
  }
  const html=fs.readFileSync('preview/Word-Isle.html','utf8');
  const start=html.indexOf('for(const data of [');
  assert(start>=0,'Missing embedded books');
  const list=JSON.parse(html.slice(html.indexOf('[',start),html.indexOf(']',start)+1));
  const ids=['ui',...books.map(v=>v.book)];
  assert.equal(list.length,ids.length);
  for(const [i,id] of ids.entries()){
    const expected=JSON.parse(fs.readFileSync(i?'books/'+id+'.json':'data/manifest.json','utf8'));
    const bytes=Buffer.from(list[i],'base64');
    assert.equal(bytes.length,expected.bytes,id+' byte length');
    const sha=crypto.createHash('sha256').update(bytes).digest('hex');
    assert.equal(sha,expected.sha256,id+' SHA-256');
    assert(html.includes(id+'  '+sha),'Missing embedded checksum for '+id);
    console.log(id,bytes.length,sha);
  }
}
(async()=>{
  checkEmbeddedBooks();
  const screens=process.argv.includes('--screens');
  if(screens)fs.mkdirSync('docs/screens',{recursive:true});
  const browser=await chromium.launch({executablePath:process.env.CHROME_PATH});
  try {
    const p=await browser.newPage({viewport:{width:1366,height:900},offline:true});
    const errors=[];
    p.on('pageerror',e=>errors.push(e.message));
    p.on('console',e=>{if(e.type()==='error') errors.push(e.text());});
    await p.addInitScript(()=>{
      window.tones=[];
      Math.random=()=>0.8123456; // Reproducible games and answer placement.
      const original=AudioBufferSourceNode.prototype.start;
      AudioBufferSourceNode.prototype.start=function(...args) {
        const data=this.buffer.getChannelData(0);
        window.tones.push([this.buffer.sampleRate,data.length,data.some(s=>Math.abs(s)>0.01),this.playbackRate.value]);
        return original.apply(this,args);
      };
    });
    const view=p.locator('canvas');
    const captures=new Set();
    const selected=new Set(['home','center','books','card','pictures','lexicon','drill','exam','games',
      'flip','boat','fish','pairs','beacon','island','island-dark','report','voice','games-dark','family',
      'progress','confirm-unit','cleared','confirm-book','orientation']);
    const capture=async name=>{
      if(!screens || !selected.has(name))return;
      assert(!captures.has(name),'Duplicate screenshot: '+name);
      const raw=await view.evaluate(c=>c.toDataURL('image/png').split(',')[1]);
      const png=Buffer.from(raw,'base64');
      assert.equal(png.readUInt32BE(16),1280);
      assert.equal(png.readUInt32BE(20),720);
      fs.writeFileSync('docs/screens/'+name+'.png',png);
      captures.add(name);
    };
    const screen=async id=>{
      await p.locator('canvas[data-page="'+id+'"]:not([aria-busy])').waitFor({timeout:10000});
    };
    const tap=async(x,y)=>{
      const b=await view.boundingBox();
      await p.mouse.click(b.x+x*b.width/1280,b.y+y*b.height/720);
      await p.locator('canvas:not([aria-busy])').waitFor({timeout:10000});
    };
    const home=async id=>{await screen(0);assert.equal(await view.getAttribute('data-book'),id);};
    const theme=async expected=>{
      // Verify both the surrounding HTML and the C++ renderer. A CSS filter
      // alone should not be sufficient to pass the dark screen check.
      assert.equal(await p.locator('html').getAttribute('data-theme'),expected);
      const level=await view.evaluate(c=>{
        const [r,g,b]=c.getContext('2d').getImageData(4,4,1,1).data;
        return (r+2*g+b)/4;
      });
      assert(expected==='dark'?level<105:level>175,'Incorrect canvas '+expected+' background: '+level);
    };
    const recordKey=(id,pupil=1)=>{
      const layout=books.find(b=>b.book===id).raw.readUInt32LE(28).toString(16);
      return 'tabword-samples-'+0x57490302+'-'+id+'-'+layout+(pupil===1?'':'-pupil-'+pupil);
    };
    const state=(id,pupil)=>p.evaluate(key=>{
      const value=localStorage.getItem(key);
      if(!value)throw Error('Missing progress for '+key);
      return Array.from(atob(value),c=>c.charCodeAt(0));
    },recordKey(id,pupil));
    const snapshot=(id,pupil)=>p.evaluate(key=>['','-stats','-previous','-manual'].map(s=>localStorage.getItem(key+s)),recordKey(id,pupil));
    const flip=async name=>{await tap(1010,381);await screen(2);await theme(name);};
    const press=async(key,page)=>{await p.keyboard.press(key);await screen(page);};
    await p.goto(pathToFileURL(path.resolve('preview/Word-Isle.html')).href);
    assert.match(await p.title(),/Tabword.*3\.2\.2/);
    await home('3a');await theme('light');await capture('home');
    await tap(366,53);await screen(27);
    assert.equal(await view.getAttribute('data-panel'),'off');
    assert(await view.evaluate(c=>c.getContext('2d').getImageData(0,0,1280,720).data
      .every((v,i)=>i%4===3||v===0)),'Locked canvas must be black');
    await press('Escape',27);
    await tap(640,500);await screen(27);
    assert.equal(await view.getAttribute('data-panel'),'on','A touch should only wake the screen');
    const bounds=await view.boundingBox();
    await p.mouse.move(bounds.x+bounds.width/2,bounds.y+bounds.height*500/720);
    await p.mouse.down();await p.waitForTimeout(180);await p.mouse.up();await screen(27);
    await p.mouse.down();await screen(0);await p.mouse.up();await home('3a');
    await tap(1032,50);await screen(8);await capture('books');
    await view.evaluate(c=>{
      window.checked=[];
      new MutationObserver(()=>{
        if(c.hasAttribute('data-checking'))window.checked.push(Number(c.dataset.checking));
      }).observe(c,{attributes:true,attributeFilter:['data-checking']});
    });
    await tap(1100,55);
    await p.locator('footer span').filter({hasText:'已重新校验'}).waitFor({timeout:3000});
    assert.deepEqual(await p.evaluate(()=>window.checked),[0,20,40,60,80,100]);
    for(const [i,book] of books.entries()){
      if(i)await press('b',8);
      await press(String(i+1),1);
      await press('2',0);await home(book.book);
      assert.equal((await state(book.book))[4],1,'Unit 2 selection');
      await tap(1048,633);await screen(1);await press('1',0);
      const n=await p.evaluate(()=>window.tones.length);
      await tap(201,470);await screen(4);
      if(!i)await capture('pictures');
      // Leave one known error for the review activity.
      await tap(105,595);await screen(5);if(!i)await capture('card');
      await tap(722,628);
      const clips=await p.evaluate(start=>window.tones.slice(start),n);
      assert.equal(clips.length,3);
      assert(clips.every(([rate,len,sound])=>rate===16000&&len>1000&&sound));
      assert.equal(clips[0][1],2*book.rows[0].voice.length);
      assert.equal(clips[2][1],2*book.rows[0].sentence.length);
      await press('Escape',0);
      await tap(641,623);await screen(6);
      await p.keyboard.type(book.rows[0].word);await press('Enter',6);await press('Enter',6);
      await press('Escape',0);
    }
    const saved=await state('4b');
    await p.reload();await home('4b');assert.deepEqual(await state('4b'),saved);
    await press('b',8);await press('1',1);await press('1',0);await home('3a');
    await tap(228,623);await screen(3);
    await tap(1116,53);await screen(9);await press('2',9);
    const untouched=await state('3a');
    await tap(335,265);assert.notDeepEqual(await state('3a'),untouched);
    await tap(335,265);assert.deepEqual(await state('3a'),untouched);
    await press('Enter',3);await press('Escape',0);
    await tap(1195,52);await screen(2);
    const light=await view.evaluate(c=>c.style.filter);
    await tap(699,281);assert.notEqual(await view.evaluate(c=>c.style.filter),light);
    await tap(1153,281);assert.equal(await view.evaluate(c=>c.style.filter),light);
    await press('Escape',0);
    const back=async id=>{await p.keyboard.press('Escape');await screen(id);};
    const open=async (idx,page,name)=>{
      await tap(157+241*(idx%5),262+276*Math.floor(idx/5));await screen(page);
      if(name)await capture(name);
    };
    const length=()=>p.evaluate(()=>window.tones.length);
    const recent=()=>p.evaluate(()=>window.tones.at(-1));
    const stats=()=>p.evaluate(()=>{
      const key=Object.keys(localStorage).find(s=>s.startsWith('tabword-samples-')&&/-3a-[0-9a-f]+-stats$/.test(s));
      if(!key)throw Error('Missing progress statistics');
      const h=localStorage.getItem(key);
      return Array.from(new Uint32Array(Uint8Array.from(atob(h),s=>s.charCodeAt(0)).buffer,0,6));
    });
    const hardware=async()=>{
      await p.locator('#hardware[open]').waitFor({timeout:3000});
      assert.match(await p.locator('#hardware p').textContent(),/Tab5/);
      await p.keyboard.press('Escape');await p.locator('#hardware[open]').waitFor({state:'hidden'});
    };
    await tap(480,53);await screen(10);
    await open(3,12);await tap(1100,53);await screen(4);
    await back(12);await back(10);
    await open(0,11);await tap(846,190);await back(10);
    await open(1,16,'lexicon');await tap(255,258);
    const firstClip=await recent();
    const words=books[0].rows.filter(w=>w.unit===0);
    assert.equal(firstClip[1],words[0].voice.length*2);
    const beforeFav=await state('3a');
    await tap(580,258);assert.notDeepEqual(await state('3a'),beforeFav);
    await tap(580,258);assert.deepEqual(await state('3a'),beforeFav);
    await tap(884,53);await tap(884,53);
    const before=await length();
    await tap(1120,53);
    await p.waitForFunction(n=>window.tones.length>=n+2,before,{timeout:5000});
    assert.equal((await recent())[1],words[1].voice.length*2);
    await tap(1120,53);await tap(1023,631);await screen(18);
    await p.keyboard.press('a');await screen(18);
    await back(16);await back(10);
    await open(2,15);await tap(201,460);await tap(1114,312);await capture('drill');
    await tap(1045,650);await screen(18);
    assert.equal((await recent())[3],12500/16000);
    const prev=await stats();
    for(const word of words.slice(0,5)){
      await p.keyboard.type(word.word);await p.keyboard.press('Enter');
    }
    await screen(19);
    const after=await stats();assert.equal(after[0]-prev[0],5);assert.equal(after[1]-prev[1],5);
    await back(15);await tap(515,536);await tap(836,535);await tap(1045,650);await screen(18);await tap(640,624);
    await tap(1098,623);await screen(18);
    assert.equal((await stats())[1]-after[1],1);
    await back(15);await back(10);
    await open(4,17);await tap(201,504);await capture('exam');await tap(1045,650);await screen(18);
    for(let i=0;i<5;i++){
      if(i%3===2)await tap(1093,164);else await p.keyboard.press('a');
    }
    await screen(19);
    await tap(1070,632);await screen(18);await back(17);await back(10);
    await open(5,13,'report');await tap(900,53);
    await tap(1110,53);await back(10);
    await open(6,23,'games');
    const pastel=await view.evaluate(c=>Array.from({length:6},(_,i)=>{
      const [r,g,b]=c.getContext('2d').getImageData(150+(i%3)*402,176+Math.floor(i/3)*276,1,1).data;
      return r>175&&g>175&&b>175;
    }));
    assert(pastel.every(Boolean),'Game cards must have a light pastel background');
    const artNames=['flip','boat','fish','pairs','beacon'];
    for(const [k,name] of artNames.entries()){
      await tap(238+(k%3)*402,265+Math.floor(k/3)*276);await screen(24);await capture(name);
      if(!k){
        await tap(1113,160);await tap(171,313);
      }else if(k===1){
        // Identify the played word by the actual length of the word clip.
        const n=(await recent())[1];
        const answer=words.filter(w=>w.voice.length*2===n);
        if(answer.length===1){
          const old=await stats();
          await p.keyboard.type(answer[0].word.toLowerCase());
          assert.equal((await stats())[0],old[0]+1);
        }
      }else if(k===2){
        // Use the visible colour change from the hint. No test-only WASM API.
        const old=await stats();
        const colors=()=>view.evaluate(c=>{
          const ctx=c.getContext('2d');
          return [[180,299],[759,299],[180,469],[759,469]].map(([x,y])=>ctx.getImageData(x,y,1,1).data.join());
        });
        for(let j=0;j<5;j++){
          const a=await colors();await tap(1102,636);const b=await colors();
          const correct=b.findIndex((v,i)=>v!==a[i]);assert(correct>=0,'Expected a visible fish hint');
          await tap(180+579*(correct%2),299+170*Math.floor(correct/2));await tap(1070,642);
        }
        const result=await stats();
        assert.equal(old[0],result[0]);assert.equal(result[1]-old[1],5);await tap(1123,610);await screen(24);
      }
      await back(23);
    }
    await back(10);await capture('center');await open(7,22,'island');await back(10);
    await open(8,21,'family');await tap(1048,612);await hardware();await back(10);
    await open(9,14);await tap(851,427);
    await tap(1110,593);
    const originalRecord=await state('3a');
    await tap(650,245);await tap(1110,593);assert.equal(await view.getAttribute('data-profile'),'2');
    await p.reload();await home('3a');assert.equal(await view.getAttribute('data-profile'),'2');
    await p.keyboard.press('c');await screen(10);await open(9,14);
    await tap(230,245);await tap(1110,593);assert.equal(await view.getAttribute('data-profile'),'1');
    assert.deepEqual(await state('3a'),originalRecord);
    await back(10);await back(0);
    await tap(1048,633);await screen(1);await p.keyboard.press('2');await home('3a');
    assert.notDeepEqual(await state('3a'),originalRecord);
    await tap(480,53);await screen(10);await open(9,14);
    await tap(1102,424);await tap(1110,593);assert.deepEqual(await state('3a'),originalRecord);
    await back(10);await back(0);
    await tap(211,470);await screen(4);await p.keyboard.press('a');await screen(5);
    await tap(319,629);await screen(20);await capture('voice');
    const n=await length();await tap(1129,52);
    assert.equal(await length(),n+1);assert.equal((await recent())[1],words[0].sentence.length*2);
    await tap(624,593);await hardware();await back(5);await back(0);
    // Give both units real progress and preserve the user's manual backup.
    await tap(1048,633);await screen(1);await press('2',0);
    await tap(201,470);await screen(4);await tap(105,595);await screen(5);
    await press('Enter',4);await back(0);
    const beforeClear=await state('3a'),prior=await snapshot('3a');
    const otherPupil=await snapshot('3a',2),otherBook=await snapshot('4b'),totals=await stats();
    assert.equal(beforeClear[4],1);assert.equal(beforeClear[10],1);assert(prior[3]);
    // The fixed ABI has two eight-byte cursor tables followed by six-byte
    // records. Bookmarks are the fifth byte of each word record.
    const expectedClear=all=>{
      const v=beforeClear.slice();
      if(all)v[4]=0;
      for(let u=0;u<(all?2:1);u++){v[9+u]=0;v[17+u]=0;}
      for(let i=0;i<(all?books[0].cards:books[0].units[0]);i++){
        const pos=26+i*6;
        v.fill(0,pos,pos+4);v[pos+5]=0;
      }
      return v;
    };
    await tap(1195,52);await screen(2);await tap(885,53);await screen(28);await capture('progress');
    await tap(612,342);await capture('confirm-unit');await back(28);
    assert.deepEqual(await snapshot('3a'),prior,'Back must leave the current records intact');
    await tap(612,342);await tap(1090,619);await capture('cleared');
    assert.deepEqual(await state('3a'),expectedClear(false));
    assert.deepEqual(await stats(),totals);
    const cleared=await snapshot('3a');
    // Simulate a rejected history write during undo. Both records must
    // roll back and the same undo must be available for a successful retry.
    await p.evaluate(key=>{
      const write=Storage.prototype.setItem;
      Storage.prototype.setItem=function(k,v){
        if(k===key){
          Storage.prototype.setItem=write;
          throw new DOMException('Simulated quota','QuotaExceededError');
        }
        return write.call(this,k,v);
      };
    },recordKey('3a')+'-stats');
    await tap(830,619);assert.deepEqual(await snapshot('3a'),cleared);
    await tap(830,619);assert.deepEqual(await state('3a'),beforeClear);
    assert.equal((await snapshot('3a'))[1],prior[1]);
    await tap(1090,619);await back(2);await back(0);
    await tap(480,53);await screen(10);await open(9,14);await tap(1110,53);await screen(28);
    await tap(206,450);await capture('confirm-book');await tap(830,619);
    assert.deepEqual(await state('3a'),beforeClear);
    await tap(206,450);await tap(1090,619);assert.deepEqual(await state('3a'),expectedClear(true));
    assert.equal((await snapshot('3a'))[3],prior[3]);
    assert.deepEqual(await snapshot('3a',2),otherPupil);assert.deepEqual(await snapshot('4b'),otherBook);
    assert.deepEqual(await stats(),totals);
    await tap(1090,619);await back(14);await p.reload();await home('3a');
    assert.deepEqual(await state('3a'),expectedClear(true));
    await tap(480,53);await screen(10);await open(9,14);
    await tap(1102,424);await tap(1110,593);assert.deepEqual(await state('3a'),originalRecord);
    await back(10);await back(0);
    console.log('Progress passed: unit and book, cancel, undo, rollback, manual backup, reload, pupil and book isolation.');
    // Compare the canvas itself, including the JPEG, before and after a
    // reload. CSS transforms alone must not pass the PNG orientation check.
    const frameHash=reverse=>view.evaluate(async(c,reverse)=>{
      const pixels=c.getContext('2d').getImageData(0,0,c.width,c.height).data;
      if(reverse)new Uint32Array(pixels.buffer).reverse();
      return Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',pixels)));
    },reverse);
    const upright=await frameHash(false),progressBeforeRotation=await state('3a');
    await tap(1195,52);await screen(2);await tap(1120,53);await screen(29);
    await capture('orientation');
    await tap(945,340);await screen(29);await back(2);await back(0);
    assert.deepEqual(await frameHash(false),upright,'A new orientation waits for reload');
    await p.reload();await home('3a');
    assert.equal(await view.getAttribute('data-orientation'),'180');
    assert.deepEqual(await frameHash(true),upright,'Inverted pixels must match the original frame');
    const invertedTap=(x,y)=>tap(1279-x,719-y);
    await invertedTap(366,53);await screen(27);
    assert.equal(await view.getAttribute('data-panel'),'off');
    await invertedTap(640,500);await screen(27);
    assert.equal(await view.getAttribute('data-panel'),'on');
    const invertedBounds=await view.boundingBox();
    await p.mouse.move(invertedBounds.x+invertedBounds.width/2,invertedBounds.y+invertedBounds.height*220/720);
    await p.mouse.down();await screen(0);await p.mouse.up();
    await invertedTap(1195,52);await screen(2);await invertedTap(1120,53);await screen(29);
    await invertedTap(336,340);await screen(29);
    assert.equal(await view.getAttribute('data-orientation'),'180');
    await p.reload();await home('3a');
    assert.equal(await view.getAttribute('data-orientation'),'0');
    assert.deepEqual(await frameHash(false),upright);
    assert.deepEqual(await state('3a'),progressBeforeRotation);
    console.log('Orientation passed: reload, pixel rotation, tap and unlock mapping, return to upright, progress intact.');
    await tap(1195,52);await screen(2);await flip('dark');await back(0);
    await tap(480,53);await screen(10);
    await open(6,23,'games-dark');await p.keyboard.press('5');await screen(24);
    await back(23);await back(10);await open(7,22,'island-dark');
    await back(10);await open(5,13);
    console.log('Study center passed: reading, timed autoplay, dictation, paper mode, exams, reports, all five games, profiles, backup, device-only notices.');
    assert.deepEqual(errors,[]);
    if(screens){
      assert.deepEqual(captures,selected);
      console.log(captures.size,'sample screenshots saved to docs/screens/');
    }
    console.log('Tabword 3.2.2 offline preview passed. Four sample books, rescan, lock, playback, spelling, dictation, results, bookmarks, progress, brightness, themes and reload.');
  } finally {await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
