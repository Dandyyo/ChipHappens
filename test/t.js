const NC=require('../app/engine.js'),fs=require('fs'),vm=require('vm'),A=require('assert');
const ctx={};ctx.self=ctx;vm.runInNewContext(fs.readFileSync(__dirname+'/../app/samples.js','utf8'),ctx);const S=ctx.SAMPLES;
const run=(t,o={})=>{const lines=t.split('\n');const m=new NC.Machine([{id:1,name:'t',lines,ctl:o.lathe?'lathe':'mill',lathe:o.lathe}],1,o);m.run();return m};
const near=(a,b,e=1e-3)=>A(Math.abs(a-b)<e,`${a} != ${b}`);const pos=(m,...e)=>e.forEach((v,i)=>v!=null&&near(m.p[i],v));
const V=(ex,v,pre='')=>{const m=run(pre+`\n#100=${ex}`);A(!m.probs.some(p=>p.sev=='feil'),ex+JSON.stringify(m.probs));v==null?A.equal(m.get(100),null):near(m.get(100),v,1e-6)};
// uttrykk
V('1+2*3',7);V('[1+2]*3',9);V('SIN[30]',.5);V('ATAN[1]/[-1]',135);V('ATAN[-1,0]',270);V('ATAN[1]',45);V('10 MOD 4',2);V('FIX[-2.7]',-2);V('FUP[2.1]',3);V('ROUND[2.5]',3);V('SQRT[16]+ABS[-3]',7);V('12 AND 10',8);V('12 OR 3',15);V('12 XOR 10',6);V('BCD[25]',37);V('BIN[37]',25);V('POW[2,10]',1024);V('LN[EXP[2]]',2);V('#0',null);V('-#1',-5,'#1=5');V('#[#1+1]',7,'#1=1\n#2=7');V('##1',9,'#1=3\n#3=9');V('2-3-4',-5);V('1.-.5',.5);V('#<LEN>*2',8,'#<LEN>=4');V('[#1 EQ 1] AND [#2 NE #0]',1,'#1=1\n#2=0');
// null-semantikk
let m=run('IF[#1EQ#0]GOTO10\n#100=1\nN10#101=2\nIF[#1EQ0]THEN#102=9\nG0X5.Y6.\nX#1Y7.');A.equal(m.get(100),null);A.equal(m.get(101),2);A.equal(m.get(102),null);pos(m,5,7);
// løkker
m=run('#1=0\n#2=0\nWHILE[#1LT3]DO1\n#3=0\nWHILE[#3LT4]DO2\n#2=#2+1\n#3=#3+1\nEND2\n#1=#1+1\nEND1\n#100=#2');A.equal(m.get(100),12);
m=run('N1 #1=1\nDO1\nEND1',{maxBlocks:500});A(m.probs.some(p=>/evig/.test(p.msg)));
// G65-argumenter type I og II, lokalt nivå, M98 deler lokale, L, P-format
m=run('O1\n#1=77\nG65 P9 A1. B2. I4. J5. I7. K9. D3 L2\n#103=#1\nM98 P30008\nM30\nO9\n#100=#1+#2*10+#4*100\n#101=#7\n#102=#9\n#110=#110+1\n#1=0\nM99\nO8\n#1=#1+1\nM99');A.equal(m.get(100),421);A.equal(m.get(101),3);A.equal(m.get(102),9);A.equal(m.get(103),77);A.equal(m.get(110),2);A.equal(m.top.loc.get(1),80);
// G66 modalt kall
m=run('O1\nG66 P9 Z-5.\nG0 X1.\nX2.\nG67\nX3.\nM30\nO9\n#100=#100+1\nM99');A.equal(m.get(100),2);
// M99 P
m=run('O1\nM98 P9\n#100=1\nN5 #101=1\nM30\nO9\nM99 P5');A.equal(m.get(100),null);A.equal(m.get(101),1);
// buer: lengde
const L=m=>m.steps.filter(s=>s.t>0).reduce((a,s)=>a+s.len,0);
m=run('G0 X10. Y0\nG3 X0 Y10. I-10. J0 F100');near(L(m),Math.PI*5,.02);pos(m,0,10);
m=run('G0 X10. Y0\nG2 X0 Y10. R10. F100');near(L(m),Math.PI*5,.02);m=run('G0 X10. Y0\nG2 X0 Y10. R-10. F100');near(L(m),Math.PI*15,.05);
m=run('G0 X10. Y0\nG3 X0 Y10. R10. F100');{const s=m.steps[1],k=((s.a+s.b)>>1)*3;near(Math.hypot(m.pts[k],m.pts[k+1]),10,.01)}
m=run('G0 X10. Y0\nG2 I-10. F100');near(L(m),Math.PI*20,.05);
m=run('G18 G0 X0 Z10.\nG3 X10. Z0 R10. F100');{const s=m.steps[1],k=((s.a+s.b)>>1)*3;near(Math.hypot(m.pts[k],m.pts[k+2]),10,.01)}
A(run('G0X0Y0\nG2X10.Y0R2.F1').probs.some(p=>/for liten/.test(p.msg)));A(run('G0X10.Y0\nG2X0Y11.I-10.J0F1').probs.some(p=>/ikke på sirkelen/.test(p.msg)));
// transformasjoner
m=run('G68 X0 Y0 R90.\nG0 X10. Y0');near(m.mp[0],0);near(m.mp[1],10);m=run('G68 X0 Y0 R90.\nG0 X10. Y0\nG69\nG0 X0');near(m.mp[1],10);
m=run('G51.1 X0\nG0 X10. Y3.');near(m.mp[0],-10);m=run('G51 X0 Y0 Z0 P2000\nG0 X10.');near(m.mp[0],20);
m=run('G10 L2 P2 X100. Y0 Z0\nG55 G0 X5.\nG54');near(m.mp[0],105);near(m.p[0],105);m=run('G0 X10.\nG92 X0\nG0 X5.');near(m.mp[0],15);m=run('G52 X5.\nG0 X1.');near(m.mp[0],6);
m=run('G16\nG0 X10. Y90.');near(m.mp[1],10);m=run('G91 G0 X1.\nX1.\nG90 X#5001');pos(m,2);m=run('#5221=50.\nG54G0X1.');near(m.mp[0],51);
// boresyklus
m=run('G0 X0 Y0 Z50.\nG99 G81 X10. Y0 Z-5. R2. F100\nX20.\nG80');near(L(m),14);pos(m,20,0,2);m=run('G0 Z50.\nG98 G81 X10. Z-5. R2. F100');pos(m,10,0,50);
m=run('G0 X0 Y0 Z50.\nG91 G99 G81 X10. Z-7. R-48. K3 F100');pos(m,30,0,2);near(L(m),21);m=run('G0 Z50.\nG83 X0 Z-10. R0 Q4. F100');near(L(m),4+5+3);
// desimalmodus
pos(run('G0 X1000',{calc:false}),1);pos(run('G0 X1000'),1000);
// skip og alarm
A.equal(run('/#100=1').get(100),null);A.equal(run('/#100=1',{skip:false}).get(100),1);m=run('#3000=5(FEIL)\n#100=1');A(m.alarm&&m.get(100)==null);A(run('#100=1/0').probs.some(p=>/null/.test(p.msg)));
m=run('#1=3.14159\nDPRNT[X#1[42]*OK]');A.equal(m.out[0].t,'X3.14 OK');
m=run('SETVN510[TOPP,BUNN]\n#[BUNN]=4\n#100=#511');A.equal(m.get(100),4);
// dreie
m=run('G0 X40. Z2.\nU-2. W-3.',{lathe:true});pos(m,19,0,-1);A.equal(m.get(5001),38);
m=run('G0 X40. Z2.\nG90 X36. Z-10. F.2\nX32.\nG0 X50.',{lathe:true});near(m.steps[1].len,2);near(m.steps[2].len,12);A.equal(m.steps.filter(s=>s.t==0).length>=5,true);
// feilmeldinger
for(const[t,r]of[['#1=[1+2',/\]/],['G1 X1. F',/mangler verdi/],['(abc',/Kommentar/],['IF[#1EQ1]X1',/GOTO eller THEN/],['#1=FOO[1]',/Ukjent funksjon/],['X1]',/Uventet \]/]])A(NC.parse(t).err&&r.test(NC.parse(t).err.msg),t+JSON.stringify(NC.parse(t).err));
// omnummerering
let r=NC.ops.renumber(['O1','N1 G0 X1.','GOTO 1','G71 P5 Q6 U1.','N5 X1','N6 X2'],10,10,'alle');A.deepEqual(r.lines,['O1','N10 G0 X1.','N20 GOTO10','N30 G71 P40 Q50 U1.','N40 X1','N50 X2']);
r=NC.ops.values(['G0 X10. (X10.)','X#1','G91 X5.','G65 P1 X3.'],'X','+',2.5,true);A.deepEqual(r.lines,['G0 X12.5 (X10.)','X#1','G91 X5.','G65 P1 X3.']);A.equal(r.skip,3);
A.deepEqual(NC.ops.spaces(['N10G1X5.Y-3.(A B)']),['N10 G1 X5. Y-3.(A B)']);
// diff mot naiv LCS: rekonstruksjon
for(let k=0;k<300;k++){const g=n=>Array.from({length:n},()=>'abcdefgh'[Math.random()*8|0]),a=g(Math.random()*40|0),b=g(Math.random()*40|0),d=NC.diff(a,b);let o=[],x=0,y=0;for(const[a0,a1,b0,b1]of d){A.deepEqual(a.slice(x,a0),b.slice(y,b0));x=a1;y=b1}A.deepEqual(a.slice(x),b.slice(y))}
{const a=Array.from({length:30000},(_,i)=>'L'+i),b=a.slice();b.splice(500,3);b[20000]='q';b.splice(9000,0,'n','m');const t=Date.now();A.equal(NC.diff(a,b).length,3);console.log('diff 30k',Date.now()-t,'ms')}
// eksempler
for(const s of S){const lines=s.text.split('\n'),lathe=1,d={id:1,name:s.name,lines,lathe,ctl:NC.detect(lines)};const t=Date.now(),a=NC.analyze(d,[d]),m=new NC.Machine([d],1,{});m.run();console.log(s.name,lathe?'dreie':'fres','blokker',m.count,'steg',m.steps.length,'min',m.time.toFixed(2),'ms',Date.now()-t,JSON.stringify(m.bounds()),m.out.map(o=>o.t),m.tools.map(t=>'T'+t.T+':'+t.cut.toFixed(2)).join(' '));console.log(a.probs,m.probs.map(p=>p.line+1+' '+p.sev+' '+p.msg));console.log(a.items.filter(i=>i.k=='tool').map(i=>i.title+' '+i.sub+' L'+(i.line+1)+' S'+i.S))}
// ytelse
{const l=['G0X0Y0Z5.','G1Z-1.F500'];for(let i=0;i<150000;i++)l.push(`X${(Math.cos(i/50)*i/2000).toFixed(3)}Y${(Math.sin(i/50)*i/2000).toFixed(3)}`);const t=Date.now();const m=new NC.Machine([{id:1,name:'x',lines:l}],1);m.run();console.log('150k linjer',Date.now()-t,'ms',m.steps.length)}
console.log('ALLE TESTER OK');
