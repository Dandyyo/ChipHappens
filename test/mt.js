const NC=require('../app/engine.js'),fs=require('fs'),vm=require('vm'),A=require('assert');
const ctx={};ctx.self=ctx;vm.runInNewContext(fs.readFileSync(__dirname+'/../app/samples.js','utf8'),ctx);
const run=(t,ctl,o={})=>{const m=new NC.Machine([{id:1,name:'t',lines:t.split('\n'),ctl,lathe:ctl!='mill'}],1,o);m.run();A(!m.probs.some(p=>p.sev=='feil'&&!o.f),JSON.stringify(m.probs));return m};
const end=(m,i=m.steps.length-1)=>{const b=m.steps[i].b*3;return m.pts.slice(b,b+3)},near=(a,b,e=2e-3)=>a.forEach((v,i)=>A(Math.abs(v-b[i])<e,a+' != '+b));
// C-akse
let m=run('M45\nG0 X40. Z5. C0.\nG0 C90.','ntx');near(end(m),[0,20,5]);m=run('G0 X40. Z5. C90.\nH90.','ntx');near(end(m),[-20,0,5]);
m=run('G0 X40. Z5. C90.\nM3 S100\nG0 X30.','ntx');near(end(m),[15,0,5]);
// diameter/radius
near(end(run('G10.9 X0\nG0 X40. Z5.','ntx')),[40,0,5]);near(end(run('G10.9 X1\nG90 G0 X40. Z5.\nG91 X10.','maz')),[25,0,5]);near(end(run('G122.1\nG0 X40. Z5.','mazt')),[40,0,5]);
// G68.1 om Y med R=90+B
m=run('T5\nG361 B-70.\nG68.1 X50. Y0 Z-20. I0 J1. K0 R20.\nG0 X0 Y0 Z10.','ntx');near(end(m),[25+10*Math.sin(Math.PI/9),0,-20+10*Math.cos(Math.PI/9)]);near(m.steps.at(-1).v,[Math.sin(Math.PI/9),0,Math.cos(Math.PI/9)]);
m=run('T5\nG361 B-70.\nG0 C90.\nG68.1 X50. Y0 Z-20. I0 J1. K0 R20.\nG0 X0 Y0 Z0\nG69.1\nG0 X60.','ntx');near(end(m,m.steps.length-2),[0,25,-20]);near(end(m),[0,30,-20]);
// verktøy NTX: T før G361 er montert, T etter er neste
m=run('T114\nG361 B0 D1.\nT1002\nG0 X50.\nG361 B-90.\nG0 X60.','ntx');A.deepEqual(m.tools.filter(t=>t.T).map(t=>t.T),[114,1002]);A.equal(m.steps.at(-1).B,-90);
// Mazak: T.. T.. M6
m=run('T01.01 T02 M6\nG0 X50.\nM6\nG0 X60.','maz');A.deepEqual(m.tools.map(t=>t.T),[1.01,2]);
// G68.2 Euler + G53.1
m=run('G10.9 X0\nG68.2 X10. Y0 Z0 I90. J30. K-90.\nG53.1\nG0 X0 Y0 Z10.','maz');near(end(m),[15,0,8.660]);A(Math.abs(m.abc[1]-30)<1e-6);
A(run('G53.1','maz',{f:1}).probs.some(p=>/G68.2/.test(p.msg)));
// G12.1: rett linje og bue i X-C
m=run('G0 X40. Z0 C0\nG12.1\nG1 X20. C10. F100\nG13.1','ntx');near(end(m),[10,10,0]);m=run('G98 G0 X40. Z0 C0\nG12.1\nG3 X0 C20. R20. F100\nG13.1','ntx');A(Math.abs(m.steps[1].len-Math.PI*10)<.02);
// G7.1: rett linje + bue (90 gr, r=5 på sylinder r=26)
{const d=5/26*180/Math.PI;m=run(`G98 G0 X52. Z0 C0\nG19 G7.1 C26.\nG1 C30. F100\nG3 C${30+d} Z5. R5.\nG7.1 C0`,'ntx');A(Math.abs(m.steps[1].len-26*Math.PI/6)<.05);A(Math.abs(m.steps[2].len-Math.PI*2.5)<.05,m.steps[2].len+'');const a=(30+d)*Math.PI/180;near(end(m),[26*Math.cos(a),26*Math.sin(a),5])}
// sidehull G87.6, R inkrementell, gjentatt ved C, K+H
m=run('G98 G0 X70. Z-10. C0\nG87.6 X40. R-3. Q5000 F100\nC180.\nG80','ntx');A.equal(m.steps.filter(s=>s.t==1).length,6);near(end(m),[-35,0,-10]);A(Math.abs(m.steps.filter(s=>s.t==1&&s.len>4.9).length)==4);
m=run('G98 G0 X50. Z5. C0\nG83 Z-10. R-3. F100 K4 H90.\nG80','ntx');A.equal(m.steps.filter(s=>s.t==1).length,4);A(Math.abs(m.abc[2]-360)<1e-9);
// Mazak-sykluser
m=run('G10.9 X1\nG0 X40. Z2.\nG95 S100 M3\nG290 X36. Z-10. F.2\nG0 X50.','maz');A(Math.abs(m.steps[2].len-12)<1e-6);
// IF/ELSE/ENDIF og DO20
for(const[v,e]of[[1,5],[2,6]])A.equal(run(`#1=${v}\nIF[#1EQ1]THEN\n#100=5\nELSE\n#100=6\nENDIF`,'maz').get(100),e);A.equal(run('#1=0\nWHILE[#1LT3]DO20\n#1=#1+1\nEND20\n#100=#1','maz').get(100),3);
A(NC.index({id:1,name:'',lines:['DO20','END20'],ctl:'ntx'}).probs.length==1);
// to revolvere
m=run('G109 L1\nT1 M6\nG0 X50. Z1.\nM950\nG109 L2\nG0 X80. Z2.\nM950\nG109 L1\nG0 Z5.','maz');near(end(m),[25,0,5]);A.deepEqual(NC.waits({lines:m.ix.doc.lines,ctl:'maz'})[2].map(w=>w.m),['M950']);
for(const s of ctx.SAMPLES){const lines=s.text.split('\n'),ctl=NC.detect(lines),d={id:1,name:s.name,lines,ctl,lathe:ctl!='mill'},a=NC.analyze(d,[d]),m=new NC.Machine([d],1,{});m.run();console.log(s.name,ctl,m.steps.length,m.time.toFixed(2)+'min',JSON.stringify(m.bounds()));if(NC.isMT(ctl)){console.log([...a.probs,...m.probs].map(p=>p.line+1+' '+p.sev+' '+p.msg));console.log(a.items.filter(i=>i.k=='tool').map(i=>[i.title,i.sub,i.line+1,i.S,i.F].join('|')),m.tools.map(t=>t.T+'@'+(t.line+1)))}}
console.log('DREIEFRES OK');
{ // C går korteste vei i absolutt
  const NC = require('../app/engine.js'), A = require('assert'); const m = new NC.Machine([{ id: 1, name: 'c', lines: 'G28U0W0\nM200\nG0X100.Z0C358.\nG1C1.F100\nG1C-2.\nG1C350.'.split('\n'), ctl: 'maz', lathe: true }], 1, {}); m.run();
  const s = m.steps.filter(s => s.t === 1).map(s => +(s.len / (Math.PI * 100 / 180)).toFixed(2)); A.deepStrictEqual(s.map(v => v * 2), [3, 3, 8], 'C korteste vei ' + s); console.log('C KORTESTE VEI OK');
}
