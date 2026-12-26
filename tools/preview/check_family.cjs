// Use an offline browser with the sample pupil. Never pair with a real device.
const {chromium}=require('playwright');
const fs=require('node:fs');
const path=require('node:path');
const {pathToFileURL}=require('node:url');
const assert=require('node:assert/strict');
const root=path.resolve(__dirname,'../..');
const capture=process.argv.includes('--screens');

async function main(){
  const browser=await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH||undefined});
  try{
    const page=await browser.newPage({offline:true,viewport:{width:390,height:844},deviceScaleFactor:2});
    const unexpected=[];
    page.on('request',r=>{if(!r.url().startsWith('file:'))unexpected.push(r.url())});
    page.on('pageerror',e=>unexpected.push(e.message));
    page.setDefaultTimeout(5000);
    const fit=async()=>assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
    const snap=async(name,fullPage=false)=>{
      await fit();
      if(!capture)return;
      const out=path.join(root,'docs/phone');
      fs.mkdirSync(out,{recursive:true});
      await page.evaluate(()=>window.scrollTo(0,0));
      await page.screenshot({path:path.join(out,name+'.png'),fullPage});
    };
    await page.goto(pathToFileURL(path.join(root,'preview/Family-Center.html')).href);
    await page.waitForSelector('#words article');
    assert.match(await page.innerText('#who'),/校园生活/);
    const bottom=await page.locator('#words article').first().evaluate(el=>el.getBoundingClientRect().bottom);
    await page.setViewportSize({width:390,height:Math.ceil(bottom)+30});
    await snap('today');
    await page.setViewportSize({width:390,height:844});
    await snap('mistakes',true);
    assert.equal(await page.locator('#words article').count(),5);
    await page.click('#more');
    assert.equal(await page.locator('#words article').count(),2);
    await page.click('#tab1');
    assert.equal(await page.locator('#days tr').count(),7);
    await snap('week',true);
    const pdf=await page.pdf({format:'A4',preferCSSPageSize:true,printBackground:true});
    assert.equal(pdf.toString('latin1').match(/\/Type \/Page\b/g).length,1);
    await page.click('#tab2');
    await snap('plan',true);
    assert.deepEqual(await page.locator('#goal0 option').allTextContents(),['5','10','12']);
    await page.selectOption('#goal0','12');
    await page.click('#goals');
    await page.selectOption('#minutes','30');
    await page.click('#limit');
    assert.equal(await page.inputValue('#goal0'),'12');
    await page.click('#tab0');
    assert.match(await page.innerText('#usage'),/30/);
    await page.click('#tab3');
    assert.equal(await page.isVisible('#file'),false);
    for(const width of [320,360,390,430,768]){
      await page.setViewportSize({width,height:844});
      for(let k=0;k<4;k++){await page.click('#tab'+k);await fit()}
    }
    await Promise.all([page.waitForEvent('load'),page.click('#lock')]);
    await page.click('#tab2');
    assert.equal(await page.inputValue('#goal0'),'10');
    assert.equal(await page.inputValue('#minutes'),'20');
    assert.equal(await page.evaluate(()=>localStorage.length),0);
    assert.deepEqual(unexpected,[]);
    console.log('PASS family demo: 5 widths, 7 mistakes, 7 days, one A4 page, 12-word cap, limit, reset, offline.');
  }finally{await browser.close()}
}
main().catch(e=>{console.error(e);process.exitCode=1});
