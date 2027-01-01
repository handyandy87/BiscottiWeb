// The features page in a headless WebKit: it runs to the end, its JSON line parses and matches the
// table, every row has one of the four states, a removed API shows as missing, a call that throws
// shows as broken, and the file keeps to ES2017 syntax. Rows that differ from the console's engine
// are expected, so the real answers aren't asserted.
//
//   PLAYWRIGHT_DIR=<dir with node_modules/playwright-core> node features-page-test.mjs
import { createRequire } from 'node:module';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const here = path.dirname(fileURLToPath(import.meta.url));
const file = path.resolve(here, '..', 'testpages', 'features', 'index.html');
const require = createRequire((process.env.PLAYWRIGHT_DIR || process.cwd()) + '/');
const { webkit } = require('playwright-core');

const failures = [];
let checks = 0;
function check(name, ok, detail) {
    checks++;
    if (!ok) {
        failures.push(name);
        console.log('FAIL ' + name + (detail === undefined ? '' : ': ' + detail));
    }
}

// ES2017 syntax: none of the later operators or declarations outside strings.
const src = fs.readFileSync(file, 'utf8');
const script = src.slice(src.indexOf('<script>') + 8, src.indexOf('</script>'));
const code = script.split('\n').filter((l) => !l.trim().startsWith('//')).join('\n')
    .replace(/'(?:[^'\\\n]|\\.)*'/g, "''");
check('no optional chaining', !/\?\./.test(code.replace(/\?\.\d/g, '')));
check('no nullish operators', !/\?\?/.test(code));
check('no object spread', !/[{,]\s*\.\.\./.test(code));
check('no arrow functions', !/=>/.test(code));
check('no class syntax', !/\bclass\s+\w/.test(code));
check('no template literals', !/`/.test(code));
check('no let or const', !/\b(let|const)\s/.test(code));
check('no network references', !/\bsrc="|<link|fetch\('http/.test(src));
try {
    const acorn = require('acorn');
    acorn.parse(script, { ecmaVersion: 2017 });
    check('acorn parses it as ES2017', true);
} catch (e) {
    if (e.code === 'MODULE_NOT_FOUND')
        console.log('SKIP acorn parses it as ES2017: acorn isn\'t installed');
    else
        check('acorn parses it as ES2017', false, e.message);
}

const browser = await webkit.launch();

async function run(init) {
    const page = await browser.newPage();
    const logs = [];
    const errors = [];
    page.on('console', (m) => logs.push(m.text()));
    page.on('pageerror', (e) => errors.push(e.message));
    page.on('console', (m) => { if (process.env.VERBOSE) console.log(m.text().slice(0, 200)); });
    if (init) await page.addInitScript(init);
    await page.goto('file://' + file);
    await page.waitForSelector('html[data-features="done"]', { timeout: 30000 });
    const report = await page.evaluate(() => window.biscottiFeatures);
    const jsonText = await page.textContent('#json');
    const tableRows = await page.$$eval('#rows tr', (trs) => trs.map((tr) => [tr.cells[0].textContent, tr.cells[1].textContent]));
    await page.close();
    return { report, jsonText, tableRows, logs, errors };
}

const plain = await run();
const states = ['have', 'partial', 'missing', 'broken'];
check('plain: no page errors', plain.errors.length === 0, plain.errors.join(' | '));
check('plain: has many rows', plain.report.total > 150, plain.report.total);
check('plain: every row has a state', plain.report.rows.every((r) => states.includes(r.status)));
check('plain: counts add up', states.reduce((n, s) => n + plain.report.counts[s], 0) === plain.report.total);
const parsed = JSON.parse(plain.jsonText);
check('plain: json has the stamps', parsed.probe === 3 && typeof parsed.webkit === 'string' && typeof parsed.wiiu === 'string' && typeof parsed.byteOrder === 'string');
check('plain: json rows match the report', parsed.rows.length === plain.report.total && parsed.rows.every((r, i) => r[1] === plain.report.rows[i].name && r[2] === plain.report.rows[i].status));
check('plain: table shows each row', plain.tableRows.length === plain.report.total && plain.tableRows.every((r, i) => r[0] === plain.report.rows[i].status && r[1] === plain.report.rows[i].name));
const jsonLog = plain.logs.find((l) => l.startsWith('biscotti-features json: '));
check('plain: the console carries the json', !!jsonLog && JSON.stringify(JSON.parse(jsonLog.slice(21))) === plain.jsonText);
check('plain: the console carries a summary', plain.logs.some((l) => /^biscotti-features: probe 3, WebKit \S+, window\.wiiu none, (big|little) endian: \d+ rows/.test(l)));
check('plain: no window.wiiu reads as missing', plain.report.rows.find((r) => r.name === 'window.wiiu').status === 'missing');
check('plain: byte order is little on the Mac', plain.report.byteOrder === 'little');
check('plain: names are unique', new Set(plain.report.rows.map((r) => r.group + r.name)).size === plain.report.total);

// A removed API, a call that throws, and one that gives the wrong answer.
const stub = await run(() => {
    delete Array.prototype.at;
    delete window.structuredClone;
    Object.defineProperty(window, 'TextEncoder', { value: function () { throw new Error('stubbed'); }, configurable: true });
    String.prototype.replaceAll = function () { return 'wrong'; };
});
const find = (r, name) => r.report.rows.find((x) => x.name === name);
check('stub: removed method is missing', find(stub, 'Array.prototype.at').status === 'missing');
check('stub: removed global is missing', find(stub, 'structuredClone').status === 'missing');
check('stub: a throwing call is broken', find(stub, 'TextEncoder').status === 'broken' && find(stub, 'TextEncoder').note === 'stubbed');
check('stub: a wrong answer is broken', find(stub, 'String.prototype.replaceAll').status === 'broken');
check('stub: the counts moved', stub.report.counts.missing > plain.report.counts.missing && stub.report.counts.broken > plain.report.counts.broken);
check('stub: an untouched row stays have', find(stub, 'Array.prototype.flat').status === 'have');
check('stub: a missing row writes the console.error line', stub.logs.includes('biscotti-feature: missing structuredClone'));
check('plain: a present row writes no missing line', !plain.logs.some((l) => l === 'biscotti-feature: missing ResizeObserver'));

// Rows that are only true when something runs: an observer that never calls back, a MediaCapabilities answer of false.
const idle = await run(() => {
    window.ResizeObserver = function () { this.observe = () => {}; this.disconnect = () => {}; };
    window.IntersectionObserver = function () { this.observe = () => {}; this.disconnect = () => {}; };
    window.MutationObserver = function () { this.observe = () => {}; this.disconnect = () => {}; };
    Object.defineProperty(navigator, 'mediaCapabilities', { value: { decodingInfo: () => Promise.resolve({ supported: false }) }, configurable: true });
});
check('idle: an observer that never calls back is broken', ['ResizeObserver', 'IntersectionObserver', 'MutationObserver'].every((n) => find(idle, n).status === 'broken'));
check('idle: a false MediaCapabilities answer is partial', find(idle, 'MediaCapabilities').status === 'partial');
check('plain: the observers call back', ['ResizeObserver', 'IntersectionObserver', 'MutationObserver'].every((n) => find(plain, n).status === 'have'));

// A fake bridge: has() must agree with capabilities, and a lying has() is broken.
const bridge = (lie) => `(() => {
    const caps = Object.freeze({ player: Object.freeze({ live: true, seek: false }), list: [1] });
    const has = (n) => { n = String(n); if (n === 'player' || n === 'player.live') return true; if (n === 'player.seek') return ${lie}; return n === 'list'; };
    window.wiiu = Object.freeze({ version: Object.freeze({ major: 1, minor: 2, patch: 3, toString() { return '1.2.3'; } }), capabilities: caps, has, player: {} });
})()`;
const good = await run(bridge(false));
check('bridge: window.wiiu is have', find(good, 'window.wiiu').status === 'have');
check('bridge: version read', good.report.wiiu === '1.2.3' && find(good, 'window.wiiu.version').status === 'have');
check('bridge: has agrees', find(good, 'window.wiiu.has').status === 'have', JSON.stringify(find(good, 'window.wiiu.has')));
const liar = await run(bridge(true));
check('bridge: a lying has is partial with the name', find(liar, 'window.wiiu.has').status === 'partial' && /player\.seek/.test(find(liar, 'window.wiiu.has').note), JSON.stringify(find(liar, 'window.wiiu.has')));

// The community rows read the version and the post member and never call post.
const community = (version) => `(() => {
    const posted = [];
    window.__posted = posted;
    window.wiiu = Object.freeze({ version: Object.freeze({ major: 1, minor: 26, patch: 0, toString() { return '1.26.0'; } }), capabilities: Object.freeze({}), has: () => false, community: Object.freeze({ version: ${version}, post() { posted.push(1); return Promise.resolve({}); } }) });
})()`;
const fields = ['thumbnail', 'bodyMemo', 'stamps', 'feeling', 'searchKeys'];
const rowOf = (r, f) => find(r, 'community.post ' + f);
check('community: no bridge reads as missing', fields.every((f) => rowOf(plain, f).status === 'missing'));
const c3 = await run(community(3));
check('community: version 3 is have for the five fields', fields.every((f) => rowOf(c3, f).status === 'have'), JSON.stringify(rowOf(c3, 'stamps')));
const c2 = await run(community(2));
check('community: version 2 is partial for the five fields', fields.every((f) => rowOf(c2, f).status === 'partial'), JSON.stringify(rowOf(c2, 'feeling')));

await browser.close();
console.log(checks + ' checks, ' + failures.length + ' failed');
process.exit(failures.length ? 1 : 0);
