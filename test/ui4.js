const {chromium}=require('../tmp/node_modules/playwright-core'),A=require('assert');
(async()=>{const b=await chromium.launch({executablePath:'/usr/bin/google-chrome'}),p=await b.newPage({viewport:{width:1500,height:920}});const er=[];p.on('pageerror',e=>er.push(e.stack));const w=t=>p.waitForTimeout(t);
await p.goto('file:///home/claude/nc/app/index.html');await w(600);await p.setInputFiles('#file',process.argv[2]);await w(2500);console.log(await p.inputValue('#stType'),await p.textContent('#stProb'),await p.textContent('#stRun'));
await p.click('.chips >> text=Operasjoner');await w(200);await p.click('#nl >> text=OP 104 MILL');await p.selectOption('#pFlt','t');await w(400);await p.screenshot({path:'tmp/r1.png'});A.equal(await p.evaluate(()=>new Set(__nc.sim.steps.filter(s=>s.k===__nc.sim.tools.findIndex(t=>t.line===38553)+1).map(s=>s.T)).values().next().value),62.01);
await p.evaluate(()=>{__nc.cm().setCursor(39815,0)});await p.click('#views [data-v="3D"]');await w(500);await p.screenshot({path:'tmp/r2.png'});
// 12
await p.keyboard.press('Control+f');A(await p.isVisible('#find'));await p.keyboard.press('Control+f');A(!await p.isVisible('#find'));
// 11
for(const id of['#bGoto','#bSet']){await p.click(id);A(await p.evaluate(()=>document.getElementById('dlg').open));await p.mouse.click(8,500);A(!await p.evaluate(()=>document.getElementById('dlg').open),id)}
await p.click('#bSet');await p.click('#d_rapid');A(await p.evaluate(()=>document.getElementById('dlg').open));await p.keyboard.press('Escape');
await p.click('#bEdit');await p.mouse.click(1400,500);A(!await p.isVisible('#menu'));
// 8
await p.click('#bNew');await p.evaluate(()=>__nc.cm().setValue('G90 G0 X1.\nG1 F FOO Y2. #1 S100\nT#575 M6\nM98P#1\nGG90B0.'));await w(700);await p.selectOption('#stType','maz');await w(400);const t=await p.evaluate(()=>[...document.querySelectorAll('#p0 .mkf,#p0 .mka')].map(x=>[x.textContent,x.title]));console.log(t);A(t.length==1&&t[0][1].split('\n').length>=3);
await p.click('[data-t=prob]');await p.screenshot({path:'tmp/r3.png'});console.log('UI4 OK',er);await b.close()})().catch(e=>{console.error(e);process.exit(1)})
