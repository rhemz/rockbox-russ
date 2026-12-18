// crlfedit.js FILE EDITS.json : apply [{old,new}] replacements to a CRLF file (texts given with \n)
const fs = require('fs');
const [file, editsFile] = process.argv.slice(2);
const raw = fs.readFileSync(file, 'utf8');
const crlf = raw.includes('\r\n');
let s = raw.replace(/\r\n/g, '\n');
for (const e of JSON.parse(fs.readFileSync(editsFile, 'utf8'))) {
  const n = s.split(e.old).length - 1;
  if (n !== 1) { console.error(`${file}: expected 1 match, found ${n}: ${e.old.slice(0, 60)}`); process.exit(1); }
  s = s.replace(e.old, () => e.new);
}
fs.writeFileSync(file, crlf ? s.replace(/\n/g, '\r\n') : s);
console.log(`${file}: ${JSON.parse(fs.readFileSync(editsFile, 'utf8')).length} edit(s)${crlf ? ' (CRLF kept)' : ''}`);
