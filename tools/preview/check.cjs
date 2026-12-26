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
      'flip','boat','fish','pairs','beacon','island','island-dark','report','voice','games-dark','family']);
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
    const state=id=>p.evaluate(id=>{
      const key=Object.keys(localStorage).find(s=>s.startsWith('tabword-samples-')&&new RegExp('-'+id+'-[0-9a-f]+$').test(s));
      if(!key)throw Error('Missing progress for '+id);
      return Array.from(atob(localStorage.getItem(key)),c=>c.charCodeAt(0));
    },id);
    const flip=async name=>{await tap(1010,381);await screen(2);await theme(name);};
    const press=async(key,page)=>{await p.keyboard.press(key);await screen(page);};
    await p.goto(pathToFileURL(path.resolve('preview/Word-Isle.html')).href);
    assert.match(await p.title(),/Tabword/);
    await home('3a');await theme('light');await capture('home');
    await tap(1032,50);await screen(8);await capture('books');
    await tap(1100,55);
    await p.locator('footer span').filter({hasText:'已重新校验'}).waitFor({timeout:3000});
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
    await tap(147,206);await screen(20);await capture('voice');
    const n=await length();await tap(1129,52);
    assert.equal(await length(),n+1);assert.equal((await recent())[1],words[0].sentence.length*2);
    await tap(624,593);await hardware();await back(5);await back(0);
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
    console.log('Tabword offline preview passed. Four sample books, playback, spelling, dictation, results, bookmarks, progress, brightness, themes and reload.');
  } finally {await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
