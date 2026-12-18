// usage: node lngdump.js file.lng lang_enum.h [maxlines]
const fs=require('fs');
const b=fs.readFileSync(process.argv[2]);
const en=fs.readFileSync(process.argv[3],'utf8');
const names={}; let i=0;
// parse enum: lines like "    LANG_FOO," in order; voice-only after LANG_LAST_INDEX_IN_ARRAY start at 0x8000
let voice=false, vi=0x8000;
for (const l of en.split(/\r?\n/)) {
  const m=l.match(/^\s*(LANG_\w+|VOICE_\w+)\s*(=\s*([0-9xa-fA-F]+))?\s*,/);
  if(!m) continue;
  if(m[3]!==undefined){ const v=parseInt(m[3]); names[v]=m[1]; i=v+1; continue;}
  names[i]=m[1]; i++;
}
console.log('header', [...b.slice(0,4)].map(x=>x.toString(16)));
let p=4; const subs=[];
const first=b.readUInt16BE(4+4); // foffset of user 0
while(p<first){ subs.push({n:b.readUInt16BE(p),size:b.readUInt16BE(p+2),off:b.readUInt16BE(p+4)}); p+=6; }
console.log('subheaders',JSON.stringify(subs));
const s=subs[0]; let q=s.off, end=s.off+s.size, cnt=0;
const lim=+(process.argv[4]||40);
while(q<end-3){ const id=b.readUInt16BE(q); q+=2; let z=q; while(b[z])z++; const str=b.slice(q,z).toString('utf8'); q=z+1;
  if(cnt++<lim) console.log(id, names[id]||'?', JSON.stringify(str)); }
console.log('strings', cnt);
