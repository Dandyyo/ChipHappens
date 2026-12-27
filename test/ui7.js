const {chromium}=require('../tmp/node_modules/playwright-core'),A=require('assert');
(async()=>{const b=await chromium.launch({executablePath:'/usr/bin/google-chrome',args:['--use-angle=swiftshader','--enable-unsafe-swiftshader']}),p=await b.newPage({viewport:{width:1500,height:920}});const er=[];p.on('pageerror',e=>er.push(e.stack));const w=t=>p.waitForTimeout(t);
await p.goto('file:///home/claude/nc/app/index.html');await w(900);
await p.evaluate(()=>document.querySelector('#p0 .tabs [title="eksempel-aksel.nc"]').click());await w(500);
// emne: forslag
await p.click('#pStock');await w(100);console.log('forslag',await p.inputValue('#d_d'),await p.inputValue('#d_l'),await p.inputValue('#d_z'));await p.fill('#d_d','52');await p.fill('#d_l','60');await p.fill('#d_z','0');await p.click('#dlg .pri');await w(300);
A.equal(await p.evaluate(()=>__nc.docs.find(d=>d.name=='eksempel-aksel.nc').stock.d),52);
// grenser
await p.click('#pLim');await w(100);await p.fill('#d_x0','28');await p.fill('#d_x1','55');await p.click('#dlg .pri');await w(700);
const pr=await p.evaluate(()=>[...document.querySelectorAll('#p0 .mkf')].map(x=>x.title));console.log(pr.slice(0,4));A(pr.some(t=>/endebegrensningen/.test(t)));
await p.click('#sE');await w(300);await p.screenshot({path:'tmp/l1.png'});
// fres-blokk på integrex
await p.evaluate(()=>document.querySelector('#p0 .tabs [title="eksempel-integrex.eia"]').click());await w(500);await p.click('#pStock');await w(100);await p.selectOption('#d_t','box');await p.click('#dlg .pri');await w(200);
console.log('blokk',await p.inputValue('#d_x0'),await p.inputValue('#d_x1'),await p.inputValue('#d_z0'));await p.selectOption('#d_t','cyl');await p.click('#dlg .pri');await w(200);await p.fill('#d_d','80');await p.fill('#d_l','70');await p.fill('#d_z','0');await p.click('#dlg .pri');await w(400);
await p.click('#sE');await w(200);await p.screenshot({path:'tmp/l2.png'});
await p.reload();await w(1000);A.equal(await p.evaluate(()=>__nc.docs.find(d=>d.name=='eksempel-integrex.eia').stock.d),80);
console.log('UI7 OK',er);await b.close()})().catch(e=>{console.error(e);process.exit(1)})
