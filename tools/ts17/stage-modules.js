// stage-modules BUILD DOTROCKBOX: copy a build's codecs and plugins into a staged
// .rockbox folder (dist/card/.rockbox), after a change of module build id.
// Codecs go to codecs/. Each .rock or .ovl replaces the file of the same name
// already in rocks/ (buildzip's layout, fixed up by hand on Windows); a new one
// goes to rocks/<category>/ from apps/plugins/CATEGORIES (sgt-* to
// games/sgt_puzzles, as buildzip does), or is reported if it has none.
// Prints what changed. No dependencies.
const fs = require('fs');
const path = require('path');

const [build, dot] = process.argv.slice(2);
if (!build || !dot) {
  console.error('usage: node stage-modules.js BUILD_DIR DOTROCKBOX_DIR');
  process.exit(2);
}
const ROCKBOX = path.join(__dirname, '..', '..', 'rockbox');

function walk(dir, ext, out = []) {
  for (const e of fs.readdirSync(dir, { withFileTypes: true })) {
    const p = path.join(dir, e.name);
    if (e.isDirectory()) walk(p, ext, out);
    else if (ext.some(x => e.name.endsWith(x))) out.push(p);
  }
  return out;
}

const categories = new Map();
for (const line of fs.readFileSync(path.join(ROCKBOX, 'apps', 'plugins', 'CATEGORIES'), 'utf8').split(/\r?\n/)) {
  const [name, cat] = line.split(',');
  if (name && cat) categories.set(name.trim(), cat.trim());
}

const staged = new Map();             // file name -> its path in dot/rocks
for (const p of walk(path.join(dot, 'rocks'), ['.rock', '.ovl'])) staged.set(path.basename(p), p);

let codecs = 0, replaced = 0, added = 0;
const unplaced = [];
fs.mkdirSync(path.join(dot, 'codecs'), { recursive: true });
for (const c of walk(path.join(build, 'lib', 'rbcodec', 'codecs'), ['.codec'])) {
  fs.copyFileSync(c, path.join(dot, 'codecs', path.basename(c)));
  codecs++;
}
for (const p of walk(path.join(build, 'apps', 'plugins'), ['.rock', '.ovl'])) {
  const name = path.basename(p);
  let dest = staged.get(name);
  if (dest) {
    replaced++;
  } else {
    const base = name.replace(/\.(rock|ovl)$/, '');
    const cat = base.startsWith('sgt-') ? 'games/sgt_puzzles' : categories.get(base);
    if (!cat) { unplaced.push(path.relative(build, p)); continue; }
    dest = path.join(dot, 'rocks', cat, name);
    fs.mkdirSync(path.dirname(dest), { recursive: true });
    added++;
    console.log(`new: rocks/${cat}/${name}`);
  }
  fs.copyFileSync(p, dest);
}
console.log(`${codecs} codecs, ${replaced} plugins replaced, ${added} added`);
if (unplaced.length) console.log(`no category, not staged: ${unplaced.join(', ')}`);
