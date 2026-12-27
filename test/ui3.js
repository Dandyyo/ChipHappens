const {chromium}=require('../tmp/node_modules/playwright-core'),A=require('assert');
(async()=>{const b=await chromium.launch({executablePath:'/usr/bin/google-chrome'}),p=await b.newPage({viewport:{width:1440,height:900}});const er=[];p.on('pageerror',e=>er.push(e.stack));const w=t=>p.waitForTimeout(t);
await p.goto('file:///home/claude/nc/app/index.html');await w(700);
const open=async n=>{await p.evaluate(n=>document.querySelector(`#p0 .tabs [title="${n}"]`).click(),n);await w(500)};
await open('eksempel-integrex.eia');A.equal(await p.inputValue('#stType'),'maz');await p.evaluate(()=>{const r=document.getElementById('sR'),s=__nc.sim;let i=s.tl.findIndex((l,k)=>s.ix.doc.lines[l]=='G99 G83 X0. Y0. Z-15. R2. Q4. F250');r.value=i;r.oninput({target:r})});await w(200);await p.screenshot({path:'tmp/m1.png'});
await open('eksempel-ntx.nc');A.equal(await p.inputValue('#stType'),'ntx');await p.click('#views [data-v="3D"]');await p.evaluate(()=>{const r=document.getElementById('sR'),s=__nc.sim;let i=s.tl.findLastIndex(l=>/^G83.5/.test(s.ix.doc.lines[l]));r.value=i;r.oninput({target:r})});await p.click('[data-t=ref]');await w(300);await p.screenshot({path:'tmp/m2.png'});
// to kanaler
await p.click('#bNew');await p.evaluate(()=>__nc.cm().setValue('%\nO1(HEAD1)\nT1\nG361 B0 D1.\nM100\nG0 X50.\nM101\nM102\nM30\n%'));await p.click('#bSplit');await w(200);await p.click('#p1 .CodeMirror');await p.click('#bNew');await p.evaluate(()=>__nc.cm().setValue('%\nO2(HEAD2)\nT0101\nM100\nG0 X50.\nM102\nM30\n%'));await w(600);await p.selectOption('#stType','ntx');await w(300);
await p.click('#bEdit');await p.click('#menu >> text=ventekoder');console.log((await p.textContent('#dlg')).replace(/\s+/g,' '));await p.click('#dlg .pri');
await p.click('[data-t=nav]');await p.click('.chips >> text=Ventekoder');await p.click('#nl >> text=M102');await w(100);A.equal(await p.evaluate(()=>__nc.panes[0].cm.getCursor().line),7);
console.log('UI3 OK',er);await b.close()})().catch(e=>{console.error(e);process.exit(1)})
