// Reuse the embedded client with a purely in-memory example. No HTTP requests.
const fs = require('node:fs'),path = require('node:path');
const root=path.resolve(__dirname,'../..');
const original=fs.readFileSync(path.join(root,'src/family_web.h'),'utf8').split('R"ISLE(')[1].split(')ISLE"')[0];
const api = `
const sample=[1,3,6,10,4,12,3,5,12,97,110,23,29,96,4800,12,4,56,528000,5,15,
 [18,14,20,11,0,8,16].map((n,i)=>[9567-i,i?(n?1:0):6,Math.floor(n/4),i?Math.max(0,n-1):12,Math.round(n*.83),n,n*37,n?1:0]),7,1,5,3,829,20,1,9567];
const mistakesDemo=[
 ['book','书','bok'],['pencil','铅笔','pensil'],['computer','电脑',''],
 ['ruler','尺子',''],['paper','纸',''],['desk','书桌',''],['basketball','篮球','']
].map(([w,zh,last],i)=>[i,w,zh,i<6?'Unit 1 · 学习用品':'Unit 2 · 课后运动',
 7-i,Math.floor((7-i)/2),Math.ceil((7-i)/2),last,i%3]);
async function call(url,method='POST',more={}){
 if(url==='/report')return JSON.stringify(sample);
 if(url==='/mistakes'){const i=Number(more['X-Offset']);return JSON.stringify([7,i,mistakesDemo.slice(i,i+5)])}
 if(url==='/goals'){[sample[3],sample[19],sample[20],sample[24]]=more['X-Goals'].split(',').map(Number);return '已更新演示目标，未写入单词机。'}
 if(url==='/limit'){sample[27]=Number(more['X-Minutes']);return '演示限时已调整，未写入单词机。'}
 throw Error('请在手机上连接真实设备后操作。');
}
`;
const html=original.replace('本机直连','离线演示')
 .replace('<section id="pair">','<section id="pair" hidden>')
 .replace('<title>','<title>示例 · ')
 .replace('<header>', '<header style="margin-bottom:10px"><small>示例学员 · 刷新页面即可还原</small></header><header>')
 .replace('离开单词机上的家长中心页面即可关闭热点。','实际设置请扫描 Tab5 上的二维码。')
 .replace(/async function call\([\s\S]*?(?=function click\()/,api)
 .replace(/clearTimeout\(expiry\);deadline=Date\.now\(\)[^\n]+/,"set('remaining','本页没有连接设备。');")
 .replace(/click\('send',[\s\S]*?<\/script>/,`
el('file').hidden=true;
el('time').onclick=()=>msg('离线演示不会修改设备时间。');
el('send').textContent='需连接真实设备';
el('send').onclick=()=>msg('离线演示不会传输文件。');
el('lock').textContent='重置演示';
el('lock').onclick=()=>location.reload();
el('pair').hidden=true;
el('code').disabled=true;
nav(0);pin='demo';report().then(controls);
</script>`);
if(html.includes('fetch(')||html.includes('XMLHttpRequest'))throw Error('Unexpected demo transport');
fs.writeFileSync(path.join(root,'preview','Family-Center.html'),html);
