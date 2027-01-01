// Endringslisten punkt 1–8, pluss funn fra ekte Integrex-program
const NC=require('../app/engine.js'),A=require('assert');
const mk=(t,ctl='maz',o={})=>{const d={id:1,name:'t',lines:t.split('\n'),ctl,lathe:ctl!='mill'};const m=new NC.Machine([d],1,o);m.run();return{a:NC.analyze(d,[d]),m,bad:()=>[...NC.analyze(d,[d]).probs,...m.probs].filter(p=>p.sev!='info')}};
for(const c of['maz','ntx']){
 let r=mk('G90G0X10Y2Z3',c);A.deepEqual(r.bad(),[]);A.deepEqual(r.m.mp,[5,2,3]);                                   // 1
 r=mk('#1=41\nM98P#1\nM30\nO41\n#100=7\nM99',c);A.deepEqual(r.bad(),[]);A.equal(r.m.get(100),7);                  // 2
 r=mk('M98P#1\n#100=1',c);A.deepEqual(r.bad(),[]);A.equal(r.m.get(100),1);
 r=mk('GG90B0.',c);A.deepEqual(r.bad(),[]);A.deepEqual(NC.parse('GG90B0.').G,[0,90]);                             // 3
 for(const t of['G90G53Z','G90G53XYZ','G90G53XY','G90G53XZY','G0X5.Z'])A.deepEqual(mk(t,c).bad(),[],t);           // 4, 5
 A.deepEqual(NC.parse('G90G53XY').words.map(w=>w.L+w.v),['G90','G53','X0','Y0']);
 r=mk('#575=7.01\nT#575 M6',c);A.equal(r.m.tools.at(-1).T,7.01);A.deepEqual(r.bad(),[]);A.deepEqual(mk('T#575 M6',c).bad(),[]); // 6
 r=mk('( WALTER VBMT (BYTTES OFTE) )\nG0(A(B)C)X5.',c);A.deepEqual(r.bad(),[]);                                    // 7
}
A.equal(NC.parse('(A (B X1').cm.length,1);A.deepEqual(NC.parse('(A (B) G0 X1').G,[0]);
let e=NC.parse('G1 X1. F FOO Y2. #1 Z[1+ S100').errs;console.log(e.map(x=>x.msg+' @'+x.s));A(e.length>=3);             // 8
A(NC.parse('G0 XABC').errs.length);
let r=mk('M98H41L2\nM30\nN41 (SUB)\n#100=#100+1\nM99');A.equal(r.m.get(100),2);A.deepEqual(r.bad(),[]);A(mk('M98H9').bad().length);A(mk('M98').bad().length);
r=mk('N11125 #1=1\nG10L50\nN11125R5\nG11');A.deepEqual(r.bad(),[]);A.equal(r.m.get(1),1);
const ie=(t,v)=>mk('#1='+v+'\n'+t).m.get(100);
for(const t of['IF[#1EQ1]THEN#100=5ELSE#100=6','IF[#1EQ1]THEN#100=5\nELSE#100=6','IF[#1EQ1]THEN#100=5\nELSE#100=6\nENDIF','IF[#1EQ1]THEN\n#100=5\nELSE\n#100=6\nENDIF']){A.equal(ie(t,1),5,t);A.equal(ie(t,2),6,t);A.deepEqual(mk('#1=1\n'+t).bad(),[],t)}
r=mk('G10.9X0\nM902\nM300\nG68X0Y0Z0I0J1K0R180.\nG68X0Y0Z0I0J0K1R180.\nG0X10.Y5.Z2.U0.');A(r.m.mp.every((v,i)=>Math.abs(v-[10,-5,-2][i])<1e-9));
r=mk('G10.9X0\nM901\nM200\nG0X10.Y0.Z0.C0.\nG97S100M3\nC90.');const n=r.m.pts.slice(-3);A(Math.abs(n[1]-10)<1e-9,'M3 er fresespindel');
console.log('LISTE OK');
