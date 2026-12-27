const {chromium}=require('../tmp/node_modules/playwright-core'),A=require('assert'),fs=require('fs');
(async()=>{const b=await chromium.launch({executablePath:'/usr/bin/google-chrome'}),p=await b.newPage({viewport:{width:1500,height:920}});const er=[];p.on('pageerror',e=>er.push(e.stack));const w=t=>p.waitForTimeout(t);
await p.goto('file:///home/claude/nc/app/index.html');await w(800);
A.deepEqual(await p.$$eval('#stType option',o=>o.map(x=>x.textContent)),['Mazak Integrex','DMG Mori NTX','Fanuc dreiebenk C/Y','Mazak QuickTurn 250']);
console.log(await p.evaluate(()=>__nc.docs.map(d=>d.name+':'+d.ctl)));
// sammenligning integrex mot rev b
await p.click('#bSplit');await w(200);await p.evaluate(()=>{document.querySelector('#p0 .tabs [title="eksempel-integrex.eia"]').click();document.querySelector('#p1 .tabs [title="eksempel-integrex-rev-b.eia"]').click()});await w(400);await p.click('#bCmp');await w(600);console.log(await p.textContent('#cInfo'));let n=await p.evaluate(()=>__nc.cmp.b.length);for(let i=0;i<n;i++)await p.click('#cR');await w(700);A.equal(await p.textContent('#cInfo'),'Programmene er like');await p.click('#cX');await p.click('#bSplit');A(/G96 S200/.test(await p.evaluate(()=>__nc.docs[2].v[0].getValue())));
// makro: rekkefølge, legg til og fjern
await p.click('[data-t=var]');A.deepEqual(await p.$$eval('#sbody .chips button',x=>x.map(y=>y.textContent)),['Alle','Felles','Lokale','System']);
await p.fill('#vn','575');await p.click('#va');await w(500);A(await p.isVisible('button[data-x="575"]'));await p.click('button[data-x="575"]');await w(500);A(!(await p.$('#st575')));
await p.evaluate(()=>document.querySelector('#p0 .tabs [title="eksempel-integrex.eia"]').click());await w(500);// oppslag
await p.click('[data-t=ref]');const g=await p.$$eval('#sbody summary',x=>x.map(y=>y.textContent));console.log(g);A(g.some(t=>/Integrex: 5-akse/.test(t))&&!g.some(t=>/NTX|QuickTurn|Fanuc dreiebenk/.test(t)));
await p.fill('#rq','M98');await w(100);const ins=await p.$$eval('#sbody [data-i]',x=>x.map(y=>y.dataset.i));console.log(ins);A.equal(ins[0].startsWith('M98 P'),true);
// angre/gjenta-ikoner
A.equal(await p.getAttribute('#bUndo','aria-label'),'Angre');A.equal(await p.getAttribute('#bRedo','aria-label'),'Gjenta');
await p.evaluate(()=>__nc.cm().replaceRange('(X)\n',{line:1,ch:0}));await p.click('#bUndo');await p.click('#bRedo');A(/^\(X\)/.test(await p.evaluate(()=>__nc.cm().getLine(1))));
// lagredialog
await p.click('#p0 .tab.on [data-x]');await w(200);A.equal(await p.textContent('#dlg h2'),'Lagre endringer?');A.deepEqual(await p.$$eval('#dlg .b button',x=>x.map(y=>[y.textContent,y.className])),[['Lagre','pri'],['Ikke lagre',''],['Avbryt','']]);await p.click('#dlg >> text=Avbryt');await w(100);
// quickturn
await p.evaluate(()=>document.querySelector('#p0 .tabs [title="eksempel-quickturn.nc"]').click());await w(600);A.equal(await p.inputValue('#stType'),'qt');await p.click('[data-t=nav]');await p.click('.chips >> text=Bakdokke');await w(200);console.log(await p.$$eval('#nl .row b',x=>x.map(y=>y.textContent)));
await p.click('#sE');await w(200);await p.screenshot({path:'tmp/q1.png'});
await p.click('[data-t=ref]');await p.fill('#rq','');await w(100);await p.screenshot({path:'tmp/q2.png'});console.log('UI5 OK',er);await b.close()})().catch(e=>{console.error(e);process.exit(1)})
