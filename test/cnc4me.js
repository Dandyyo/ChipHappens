// Kjører makroeksemplene fra github.com/cnc4me/macro-programming-examples (MIT) gjennom tolken
const NC=require('../app/engine.js'),fs=require('fs'),A=require('assert'),D=process.argv[2]||'/tmp/ext/mpe';
const files=['programs','examples'].flatMap(d=>fs.readdirSync(D+'/'+d).map(f=>D+'/'+d+'/'+f));
const docs=files.map((f,i)=>({id:i+1,name:f.split('/').pop(),lines:fs.readFileSync(f,'utf8').replace(/\r/g,'').split('\n'),ctl:'mill'}));
for(const d of docs){const a=NC.analyze(d,docs),m=new NC.Machine(docs,d.id,{});m.run();console.log('##',d.name,'blokker',m.count,'alarm',m.alarm&&m.alarm.n);for(const p of [...a.probs,...m.probs])console.log('  ',p.sev,'l.'+(p.line+1),p.msg)}
// fasit
const run=(id,lines,o={})=>{const ds=[...docs,{id:99,name:'kall',lines,ctl:'mill'}];const m=new NC.Machine(ds,99,o);m.run();return m};
let m=run(99,['G0 Z1.','G65 P7981 Z-7.88 D-.4 S6000 F60.','M30']);A(!m.alarm,'dypbor');const z=m.steps.filter(s=>s.t==1).map(s=>+m.pts[s.b*3+2].toFixed(3));console.log('dypbor Z',z,'slutt',m.p[2]);A.deepEqual(z,[-.4,-7.88]);A.equal(m.p[2],1);
m=run(99,['G65 P7981 Z-7.88 D.4 S6000 F60.']);A.equal(m.alarm.n,6);A.equal(m.alarm.msg,'PILOT DEPTH MUST BE NEGATIVE [-D]');
m=run(99,['G65 P7981 Z-7.88 E-7.75 D-.4 S6000 F60.']);A.deepEqual(m.steps.filter(s=>s.t==1).map(s=>[+m.pts[s.b*3+2].toFixed(3),s.F]),[[-.4,20],[-7.5,60],[-7.88,19.8],[-7.88,60]]);
m=run(99,['#100=5','#147=7','#148=9',...docs.find(d=>d.name=='CLEAR_VARIABLE_RANGE.nc').lines]);A.equal(m.get(100),null);A.equal(m.get(147),null);A.equal(m.get(148),9);
m=run(99,['#3001=0','G1 X100. F1000','#551=#3001/1000']);A(Math.abs(m.get(551)-6)<1e-6,'timer '+m.get(551));
console.log('CNC4ME OK');
