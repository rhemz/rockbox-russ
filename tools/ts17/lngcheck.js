// usage: node lngcheck.js lang_core.c file.lng...  -> compare .lng (english) ids vs builtin array order
const fs=require('fs');
const c=fs.readFileSync(process.argv[2],'utf8');
const arr=c.split('language_strings[LANG_LAST_INDEX_IN_ARRAY] = {')[1].split('};')[0];
const builtin=[...arr.matchAll(/\(unsigned char \*\)"((?:[^"\\]|\\.)*)"/g)].map(m=>JSON.parse('"'+m[1].replace(/\\x([0-9a-fA-F]{2})/g,'\\u00$1')+'"'));
console.log('builtin strings',builtin.length);
for (const f of process.argv.slice(3)) {
  const b=fs.readFileSync(f); const size=b.readUInt16BE(6), off=b.readUInt16BE(8);
  let q=off,end=off+size,n=0,bad=0,maxid=0;
  while(q<end-3){const id=b.readUInt16BE(q);q+=2;let z=q;while(b[z])z++;const s=b.slice(q,z).toString('utf8');q=z+1;n++;maxid=Math.max(maxid,id);
    if(f.includes('english') && builtin[id]!==s){ if(bad++<5) console.log('  MISMATCH',id,JSON.stringify(s),'builtin',JSON.stringify(builtin[id]));}}
  console.log(f.split('/').pop(),'strings',n,'maxid',maxid,'size',size,'mismatches',bad);
}
