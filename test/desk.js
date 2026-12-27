const {_electron}=require('../tmp/node_modules/playwright-core'),fs=require('fs'),A=require('assert');
(async()=>{const D='/home/claude/nc/tmp/d';fs.rmSync(D,{recursive:true,force:true});fs.mkdirSync(D+'/cfg',{recursive:true});const f=D+'/O77.nc',g=D+'/O78.nc';
fs.writeFileSync(f,Buffer.from('%\r\nO77 (KJØR SPÅN)\r\nG0 X1. Y1.\r\nG65 P78 A5.\r\nM30\r\n%\r\n','latin1'));fs.writeFileSync(g,'%\nO78\nG1 X#1 F100\nM99\n%\n');
const go=(...a)=>_electron.launch({executablePath:process.argv[2],args:['--no-sandbox',...a],env:{...process.env,XDG_CONFIG_HOME:D+'/cfg',APPIMAGE_EXTRACT_AND_RUN:'1'},timeout:90000});
let a=await go(f,g),p=await a.firstWindow();const er=[];p.on('pageerror',e=>er.push(e.message));await p.waitForTimeout(2500);
console.log(await p.evaluate(()=>__nc.docs.map(d=>[d.name,d.enc,d.eol])));await p.evaluate(()=>document.querySelector('#p0 [title$="O77.nc"]').click());await p.waitForTimeout(500);
A(await p.evaluate(()=>__nc.sim.steps.some(s=>s.t==1&&Math.abs(s.len-2)<1e-6)),'kall mellom filer');
await p.evaluate(()=>__nc.cm().replaceRange('G0 Z9.\n',{line:2,ch:0}));await p.waitForTimeout(400);await p.click('#bSave');await p.waitForTimeout(400);
const t=fs.readFileSync(f).toString('latin1');A.equal(t,'%\r\nO77 (KJØR SPÅN)\r\nG0 Z9.\r\nG0 X1. Y1.\r\nG65 P78 A5.\r\nM30\r\n%\r\n');
await new Promise(r=>setTimeout(r,50));fs.appendFileSync(f,'X');await p.evaluate(()=>__nc.cm().replaceRange('G0 Z8.\n',{line:2,ch:0}));await p.click('#bSave');await p.waitForTimeout(300);A(/endret på disken/.test(await p.textContent('#dlg')));await p.click('#dlg .b button');
await p.waitForTimeout(700);await p.screenshot({path:'/home/claude/nc/tmp/desk.png'});await p.evaluate(()=>desk.dirty(false));await p.waitForTimeout(100);await a.close();
a=await go();p=await a.firstWindow();await p.waitForTimeout(1500);A(await p.evaluate(()=>__nc.docs.some(d=>d.name=='O77.nc'&&/Z8/.test(d.v[0].getValue()))),'økt gjenopprettet');
// stor fil
console.log('150k:',await p.evaluate(async()=>{const c=__nc.cm();let s='O5\nG0X0Y0Z5.\nG1Z-1.F500\n';for(let i=0;i<150000;i++)s+=`X${(Math.cos(i/50)*i/2000).toFixed(3)}Y${(Math.sin(i/50)*i/2000).toFixed(3)}\n`;const t=performance.now();c.setValue(s);while(!(__nc.sim&&__nc.sim.steps.length>150000&&__nc.sim.done&&/blokker,/.test(document.getElementById('stRun').textContent)))await new Promise(r=>setTimeout(r,50));const a=performance.now()-t;const r=document.getElementById('sR'),u=performance.now();r.value=75000;r.oninput({target:r});return [Math.round(a)+' ms til ferdig plott',Math.round(performance.now()-u)+' ms per spoling']}));
await p.evaluate(()=>desk.dirty(false));await p.waitForTimeout(100);await a.close();console.log('SKRIVEBORD OK',er)})().catch(e=>{console.error(e);process.exit(1)})
