const {chromium}=require('../tmp/node_modules/playwright-core'),A=require('assert');
(async()=>{const b=await chromium.launch({executablePath:'/usr/bin/google-chrome',args:['--allow-file-access-from-files']});
const c=await b.newContext({viewport:{width:1440,height:900}}),p=await c.newPage();const er=[];p.on('pageerror',e=>er.push(e.stack));p.on('console',m=>m.type()=='error'&&er.push(m.text()));
const U='file:///home/claude/nc/app/index.html',S=n=>p.screenshot({path:'/home/claude/nc/tmp/'+n+'.png'}),w=t=>p.waitForTimeout(t);
await p.goto(U);await w(900);await S('1');
await p.click('[data-t=var]');await w(100);A(/#110/.test(await p.textContent('#sbody')));for(let i=0;i<60;i++)await p.keyboard.press('F10');await p.evaluate(()=>{const r=document.getElementById('sR');r.value=60;r.oninput({target:r})});await w(200);await S('2');
await p.click('#bCmp');await w(500);console.log(await p.textContent('#cInfo'));await p.click('#cNext');await w(200);await S('3');
let n=await p.evaluate(()=>__nc.cmp.b.length);await p.click('#cR');await w(700);A.equal(await p.evaluate(()=>__nc.cmp.b.length),n-1);
for(let i=0;i<n-1;i++)await p.click('#cR');await w(600);A.equal(await p.textContent('#cInfo'),'Programmene er like');
A(await p.evaluate(()=>__nc.docs[0].v[0].getValue()===__nc.docs[1].v[0].getValue()));await p.click('#cX');await p.click('#bSplit');
await p.evaluate(()=>document.querySelector('#p0 .tabs [data-d="3"]').click());await w(500);await p.click('[data-t=nav]');await w(200);await S('4');
await p.keyboard.press('Control+g');await p.keyboard.type('T0303');await p.keyboard.press('Enter');A.equal(await p.evaluate(()=>__nc.cm().getCursor().line),31);
await p.keyboard.press('Alt+ArrowDown');A.equal(await p.evaluate(()=>__nc.cm().getCursor().line),40);
await p.keyboard.press('Control+f');await p.keyboard.type('M3');await p.keyboard.press('Enter');await w(100);console.log(await p.textContent('#fn'));await p.keyboard.press('Escape');
await p.click('#bNew');await p.evaluate(()=>__nc.cm().replaceSelection('G0 X0 Y0 Z5.\nG1 Z-1. F100\nGOTO 77\n#1=[2\n'));await w(700);await p.click('[data-t=prob]');console.log(await p.textContent('#sbody'));
await p.click('#bEdit');await w(100);await p.click('#menu >> text=Omnummerer');await p.click('#dlg .pri');await w(400);console.log(await p.evaluate(()=>__nc.cm().getValue()));
await p.keyboard.press('Control+Space');
await p.reload();await w(800);A.equal(await p.evaluate(()=>__nc.docs.length),6);
for(const[wd,h,n]of[[720,820,'5'],[390,800,'6']]){const q=await (await b.newContext({viewport:{width:wd,height:h},colorScheme:wd==720?'dark':'light'})).newPage();q.on('pageerror',e=>er.push(e.stack));await q.goto(U);await q.waitForTimeout(900);await q.screenshot({path:`tmp/${n}.png`});if(wd==390){await q.click('#mob [data-m=plot]');await q.waitForTimeout(300);await q.screenshot({path:'tmp/7.png'});A(await q.evaluate(()=>document.documentElement.scrollWidth<=390))}}
console.log('FEIL:',er);await b.close()})().catch(e=>{console.error(e);process.exit(1)})
