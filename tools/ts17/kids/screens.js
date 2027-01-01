// screens.js : draw the simulated screens in docs/ts17/kids-mode-guide.md.
// Run from anywhere: node tools/ts17/kids/screens.js
// They are drawings of the TS17's 128x160 screen (black, no backdrop, as
// this fork sets it), with the wording the build shows, not photographs.
// Keep the wording in step with apps/lang/english.lang and the lists with
// apps/root_menu.c (root_menu_kids) and tools/ts17/kids/plugins.default.
const fs = require('fs');
const path = require('path');
const out = path.join(__dirname, '../../../docs/ts17/img/kids');
const W = 128, H = 160, LINE = 11, FONT = 8;
const esc = s => s.replace(/&/g, '&amp;').replace(/</g, '&lt;');
const text = (x, y, s, fill, anchor) =>
    `<text x="${x}" y="${y}" fill="${fill}"` +
    (anchor ? ` text-anchor="${anchor}"` : '') + `>${esc(s)}</text>`;

function frame(body, label) {
    return `<svg xmlns="http://www.w3.org/2000/svg" viewBox="-6 -6 ${W + 12} ${H + 12}" ` +
        `width="${(W + 12) * 2}" height="${(H + 12) * 2}" role="img" aria-label="${esc(label)}">\n` +
        `<rect x="-6" y="-6" width="${W + 12}" height="${H + 12}" rx="6" fill="#2b2b2b"/>\n` +
        `<rect width="${W}" height="${H}" fill="#000"/>\n` +
        `<clipPath id="s"><rect width="${W}" height="${H}"/></clipPath>\n` +
        `<g clip-path="url(#s)" font-family="DejaVu Sans Mono, Consolas, Menlo, monospace" ` +
        `font-size="${FONT}">\n${body}\n</g>\n</svg>\n`;
}
// a list screen: title, items, the selected one as a bar
function list(title, items, sel) {
    let b = text(W / 2, 9, title, '#fff', 'middle') +
        `\n<rect y="12" width="${W}" height="1" fill="#666"/>`;
    items.forEach((it, i) => {
        const y = 16 + i * LINE;
        if (i === sel)
            b += `\n<rect y="${y}" width="${W}" height="${LINE}" fill="#fff"/>`;
        b += '\n' + text(3, y + 8.5, it, i === sel ? '#000' : '#fff');
    });
    return b;
}
// a message box over a dimmed list, as Rockbox's splash
function splash(lines, under) {
    const h = lines.length * LINE + 8, y = (H - h) / 2;
    let b = (under ? `<g opacity="0.35">${under}</g>\n` : '') +
        `<rect x="8" y="${y}" width="${W - 16}" height="${h}" fill="#000" stroke="#fff"/>`;
    lines.forEach((l, i) => {
        b += '\n' + text(W / 2, y + 12 + i * LINE, l, '#fff', 'middle');
    });
    return b;
}
const kidsMenu = list('Rockbox',
    ['Files', 'Resume Playback', 'Recording', 'FM Radio', 'Bluetooth', 'Plugins'], 0);
const screens = {
    'main-menu': ['The main menu of a locked player', kidsMenu],
    'plugins': ['Plugins on a locked player: the allowed list',
        list('Plugins', ['2048', 'clock', 'stopwatch', 'countdown_timer', 'lamp',
                         'starfield'], 0)],
    'plugins-bedtime': ['Plugins at bedtime',
        splash(['Plugins are closed', 'until morning'], kidsMenu)],
    'files-day': ['Files by day (example folders)',
        list('Files', ['Audiobooks', 'Music', 'Podcasts', 'Recordings'], 1)],
    'files-bedtime': ['Files at bedtime: no Music folder',
        list('Files', ['Audiobooks', 'Podcasts', 'Recordings'], 0)],
    'now-playing-menu': ['The menu on Now Playing',
        list('Playback Settings', ['Shuffle', 'Repeat'], 0)],
    'pin': ['The PIN prompt, two keys in',
        splash(['Parent PIN', '**--'], kidsMenu)],
    'parent-session': ['After the right PIN',
        splash(['Parent mode until', 'power off'], kidsMenu)],
    'settings-kids-mode': ['Settings > Kids Mode in a parent session',
        list('Kids Mode', ['Turn Off Kids Mode', 'Lock Now', 'Change PIN',
            'Allowed Plugins', 'Add or Remove Plugin', 'Bedtime Lock',
            'Bedtime Start', 'Bedtime End', 'Reset Kids Mode to Defaults'], 5)],
};
for (const [name, [label, body]] of Object.entries(screens))
    fs.writeFileSync(path.join(out, name + '.svg'), frame(body, label));
console.log(Object.keys(screens).length + ' screens in ' + out);
