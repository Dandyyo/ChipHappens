const {chromium}=require('../tmp/node_modules/playwright-core'),A=require('assert');
(async()=>{const b=await chromium.launch({executablePath:'/usr/bin/google-chrome'}),p=await b.newPage({viewport:{width:1300,height:800}});const er=[];p.on('pageerror',e=>er.push(e.stack));const w=t=>p.waitForTimeout(t);
await p.goto('file:///home/claude/nc/app/index.html');await w(700);const L=()=>p.evaluate(()=>__nc.cm().getCursor().line+1);
// plott-klikk -> linje
await p.click('#views [data-v=XY]');await w(200);const r=await p.evaluate(()=>{const r=document.querySelector('#cvs canvas').getBoundingClientRect();return[r.x,r.y,r.width,r.height]});
let hit=0;for(let y=20;y<r[3]-20&&!hit;y+=4){await p.mouse.click(r[0]+r[2]*.42,r[1]+y);if(await L()>1)hit=await L()}console.log('plottklikk -> linje',hit);A(hit>1);
// F12 på makrokall
await p.evaluate(()=>{__nc.cm().setCursor(47,6);__nc.cm().focus()});await p.keyboard.press('F12');A.equal(await p.evaluate(()=>__nc.cm().getLine(__nc.cm().getCursor().line).slice(0,5)),'O9110');await p.keyboard.press('Alt+ArrowLeft');A.equal(await L(),48);
// stoppunkt
await p.evaluate(()=>{const g=[...document.querySelectorAll('.CodeMirror-linenumber')].find(e=>e.textContent=='49');g.dispatchEvent(new MouseEvent('mousedown',{bubbles:true,clientX:g.getBoundingClientRect().x+5,clientY:g.getBoundingClientRect().y+5}))});await w(50);A.equal(await p.evaluate(()=>__nc.docs[0].bps.size),1);
await p.evaluate(()=>{const v=document.getElementById('sV');v.value=3;v.oninput({target:v})});await p.click('#s0');await p.keyboard.press('F5');await w(900);A(/Stoppunkt på linje 49/.test(await p.textContent('#stMsg')));
// startverdi for variabel
await p.click('[data-t=var]');await p.fill('#vn','530');await p.click('#va');await w(400);await p.fill('#st530','12,5');await p.keyboard.press('Tab');await w(400);A.equal(await p.evaluate(()=>__nc.sim.get(530)),12.5);
// søk/erstatt med regex og gruppe
await p.keyboard.press('Control+f');await p.check('#fRe');await p.fill('#fq','F(\\d+)$');await p.fill('#fr','F$1.');await p.click('#fAll');await w(400);A(/X90. F600\./.test(await p.evaluate(()=>__nc.cm().getValue())));await p.click('#fX');
await p.click('#bUndo');A(!/F600\./.test(await p.evaluate(()=>__nc.cm().getValue())));
// endre verdier
await p.click('#bEdit');await p.click('#menu >> text=Endre verdier');await p.selectOption('#d_L','S');await p.selectOption('#d_op','*');await p.fill('#d_v','0,5');await p.click('#dlg .pri');await w(100);A(/S600 M3/.test(await p.evaluate(()=>__nc.cm().getValue())));await p.click('#bUndo');
// oppslag + sett inn
await p.click('[data-t=ref]');await p.fill('#rq','G83');await w(50);A(/Dypboring/.test(await p.textContent('#sbody')));
// hover
await p.evaluate(()=>__nc.cm().scrollTo(0,0));const q=await p.evaluate(()=>{const c=__nc.cm().charCoords({line:9,ch:5},'window');return[c.left+3,c.top+8]});await p.mouse.move(...q);await w(500);console.log('hjelp:',await p.textContent('#tip'));
await p.click('#bCmp');for(let i=0;i<5;i++)await p.click('#cNext');await w(300);await p.screenshot({path:'tmp/8.png'});
const al=await p.evaluate(()=>{const[a,b]=__nc.panes.map(p=>p.cm);const f=(c,t)=>{for(let i=0;i<c.lineCount();i++)if(c.getLine(i).startsWith(t))return c.heightAtLine(i,'local')};return['O9100','O9110','N400'].map(t=>f(a,t)-f(b,t))});A.deepEqual(al.map(Math.round),[0,0,0]);
await p.click('#bSet');await w(100);await p.screenshot({path:'tmp/9.png'});console.log('UI2 OK',er);await b.close()})().catch(e=>{console.error(e);process.exit(1)})
