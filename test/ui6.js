const {chromium}=require('../tmp/node_modules/playwright-core'),A=require('assert');
(async()=>{const b=await chromium.launch({executablePath:'/usr/bin/google-chrome'}),p=await b.newPage({viewport:{width:1500,height:920}});const er=[];p.on('pageerror',e=>er.push(e.stack));const w=t=>p.waitForTimeout(t);
await p.goto('file:///home/claude/nc/app/index.html');await w(800);
await p.evaluate(()=>document.querySelector('#p0 .tabs [title="eksempel-integrex.eia"]').click());await w(500);
const ln=await p.evaluate(()=>{const c=__nc.cm();for(let i=0;i<c.lineCount();i++)if(/^G271 P/.test(c.getLine(i))){c.setCursor(i,0);c.focus();return i}});
await p.keyboard.press('F9');await w(200);console.log(await p.textContent('#cyh'),'|',await p.textContent('#cyp'));A.equal(await p.inputValue('#cy_1u'),'0.4');
await p.fill('#cy_1u','0.6');await w(50);A(/U0\.6/.test(await p.textContent('#cyp')));await p.screenshot({path:'tmp/c1.png'});await p.click('#cyok');await w(200);
A.equal(await p.evaluate(l=>__nc.cm().getLine(l),ln),'G271 P10 Q20 U0.6 W0.1 F0.3');A.equal(await p.evaluate(l=>__nc.cm().getLine(l-1),ln),'G271 U2. R0.5');
// ny syklus fra menyen
await p.evaluate(()=>{const c=__nc.cm();c.setCursor(c.lineCount()-3,0)});await p.click('#bEdit');await p.click('#menu >> text=Syklusveiviser');await w(150);
await p.selectOption('#cys',{label:'G83  Dypboring'});await w(100);await p.click('#cyok');await w(100);console.log(await p.textContent('#cye'));A(await p.evaluate(()=>document.getElementById('dlg').open));
await p.fill('#cy_0z','-30.');await p.fill('#cy_0qq','4');await p.fill('#cy_0f','250');await p.screenshot({path:'tmp/c2.png'});await p.click('#cyok');await w(200);
const n=await p.evaluate(()=>{const c=__nc.cm(),l=c.getCursor().line;return [c.getLine(l-1),c.getLine(l)]});console.log(n);
// fra oppslaget
await p.click('[data-t=ref]');await p.fill('#rq','G276');await w(100);await p.click('#sbody span.fy');await w(150);A(/G276/.test(await p.textContent('#cyh')));await p.click('#cyx');
await p.fill('#rq','');await w(100);await p.screenshot({path:'tmp/c3.png'});console.log('UI6 OK',er);await b.close()})().catch(e=>{console.error(e);process.exit(1)})
