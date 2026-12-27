const NC=require('../app/engine.js'),fs=require('fs');const t=fs.readFileSync(process.argv[2],'latin1'),lines=t.replace(/\r\n?/g,'\n').split('\n');
const ctl=process.argv[3]||NC.detect(lines),d={id:1,name:'p.eia',lines,ctl,lathe:ctl!='mill'};let T=Date.now();const a=NC.analyze(d,[d]);console.log(ctl,lines.length,'analyse',Date.now()-T,'ms');T=Date.now();
const m=new NC.Machine([d],1,{});m.run();console.log('sim',Date.now()-T,'ms blokker',m.count,'steg',m.steps.length,'min',m.time.toFixed(1),JSON.stringify(m.bounds()),'linje',m.line+1,'progs',a.ix.progs.length);
const g={};for(const[k,ps]of[['A',a.probs],['S',m.probs]])for(const p of ps){const s=k+' '+p.sev+' '+p.msg.replace(/[-\d.]+/g,'#');(g[s]=g[s]||[]).push(p)}
for(const[s,l]of Object.entries(g).sort((a,b)=>b[1].length-a[1].length).slice(0,50))console.log(l.length,s,'| l.',l[0].line+1,':',lines[l[0].line].slice(0,90));
console.log(m.tools.slice(0,60).map(t=>`T${t.T}@${t.line+1} B${t.B} s${t.sp} ${t.cut.toFixed(1)}`).join(' | '));
