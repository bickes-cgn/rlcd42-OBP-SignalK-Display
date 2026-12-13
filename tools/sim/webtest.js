// Test of web/index.html in jsdom with the JSON the firmware handlers produced (tools/sim/hwout).
// usage: NODE_PATH=<dir with jsdom>/node_modules node webtest.js
const fs = require('fs'), path = require('path');
const { JSDOM } = require('jsdom');
const dir = __dirname;
const fixture = n => fs.readFileSync(path.join(dir, 'hwout', n), 'utf8');
const html = fs.readFileSync(path.join(dir, '..', '..', 'web', 'index.html'), 'utf8');
const posts = [], errors = [];
let fails = 0;
const check = (c, t) => { console.log((c ? 'ok    ' : 'FAIL  ') + t); if (!c) fails++; };

const dom = new JSDOM(html, {
  runScripts: 'dangerously', url: 'http://rlcd42.local/', pretendToBeVisual: true,
  beforeParse(w) {
    w.fetch = (url, opt) => {
      const u = String(url), method = (opt && opt.method) || 'GET';
      if (method === 'POST') { posts.push({ url: u, body: opt.body }); return Promise.resolve({ ok: true, text: () => Promise.resolve('{"ok":true}') }); }
      const file = u.startsWith('/api/config') ? 'config.json' : u.startsWith('/api/meta') ? 'meta.json' : u.startsWith('/api/state') ? 'state.json' : null;
      if (!file) return Promise.reject(new Error('unexpected ' + u));
      return Promise.resolve({ ok: true, json: () => Promise.resolve(JSON.parse(fixture(file))) });
    };
    w.addEventListener('error', e => errors.push(e.message));
    w.confirm = () => true;
    w.setInterval = () => 0;
  }
});
const w = dom.window, d = w.document;
const wait = ms => new Promise(r => setTimeout(r, ms));
const fire = (e, type) => e.dispatchEvent(new w.Event(type, { bubbles: true }));
const setSel = (s, v) => { s.value = v; fire(s, 'change'); };

(async () => {
  await wait(300);
  const cards = () => d.querySelectorAll('#pageList .card');
  const cfg0 = JSON.parse(fixture('config.json'));
  check(cards().length === cfg0.pages.length, 'one card per configured page (' + cards().length + ')');
  check(cards()[0].querySelector('select').value === 'Fluid', 'first page is the Fluid page');
  check(cards()[0].querySelectorAll('select').length === 3, 'Fluid page: type, one value, tank type');
  check(d.querySelector('#cSk').textContent.indexOf('verbunden') > 0, 'status chip shows Signal K state');
  check(d.querySelector('#keys').children.length === 6, 'six soft keys shown');

  // add a page and turn it into a six value page
  d.querySelector('#pages > button').click();
  check(cards().length === cfg0.pages.length + 1, 'page added');
  let last = cards()[cards().length - 1];
  setSel(last.querySelector('select'), 'SixValues');
  last = cards()[cards().length - 1];
  const slots = last.querySelectorAll('.grid select');
  check(slots.length === 6, 'SixValues offers six value slots');
  ['SOG', 'COG', 'DBT', 'AWS', 'AWA', 'xdrRPM'].forEach((v, i) => setSel(slots[i], v));
  check([...slots[5].options].some(o => o.textContent === 'RPM'), 'xdr prefix hidden in the value list');
  // move it to the top, delete the Fluid page
  for (let i = cards().length - 1; i > 0; i--) cards()[i].querySelectorAll('button')[0].click();
  check(cards()[0].querySelector('select').value === 'SixValues', 'page moved to first position');
  cards()[1].querySelector('button.warn').click();
  check(cards().length === cfg0.pages.length && cards()[1].querySelector('select').value !== 'Fluid', 'page deleted');

  // values tab
  const rows = d.querySelectorAll('#valTable tr');
  check(rows.length === cfg0.values.length + 1, 'value table lists all values (' + (rows.length - 1) + ')');
  const live = d.querySelector('[data-live="SOG"]').textContent;
  check(live === '6.22 kn', 'live value shown in the table: ' + live);
  [...d.querySelectorAll('#values > button')].pop().click();
  const newRow = [...d.querySelectorAll('#valTable tr')].pop();
  const inputs = newRow.querySelectorAll('input');
  inputs[0].value = 'xdrEngHours'; fire(inputs[0], 'change');
  const pathInput = [...d.querySelectorAll('#valTable tr')].pop().querySelectorAll('input')[1];
  pathInput.value = 'propulsion.main.runTime'; fire(pathInput, 'change');

  // settings and network
  const speed = [...d.querySelectorAll('#setList .row')].find(r => r.textContent.startsWith('Geschwindigkeit')).querySelector('select');
  setSel(speed, 'km/h');
  const host = d.querySelector('#skList input'); host.value = '10.10.10.1'; fire(host, 'change');
  check(d.querySelectorAll('#sensList input').length === 10, 'sensor paths editable');

  w.save();
  await wait(50);
  const post = posts.find(p => p.url === '/api/config');
  check(!!post, 'save posts the configuration');
  const sent = JSON.parse(post.body);
  check(sent.pages[0].type === 'SixValues' && sent.pages[0].values.join() === 'SOG,COG,DBT,AWS,AWA,xdrRPM', 'new page with its values is saved');
  check(!sent.pages.some(p => p.type === 'Fluid'), 'deleted page is gone');
  check(sent.settings.speedFormat === 'km/h', 'changed setting is saved');
  check(sent.signalk.host === '10.10.10.1', 'server address is saved');
  check(sent.values.some(v => v.name === 'xdrEngHours' && v.path === 'propulsion.main.runTime'), 'new value is saved');
  check(sent.wifi.pass === '********', 'masked WiFi password is passed through unchanged');
  fs.writeFileSync(path.join(dir, 'hwout', 'posted.json'), post.body);

  // device controls
  d.querySelectorAll('#pages .row button')[1].click();
  await wait(20);
  check(posts.some(p => p.url === '/api/button?b=key&long=0'), 'KEY button of the web page');
  check(errors.length === 0, 'no script errors ' + errors.join('; '));
  console.log(fails ? 'FAILED' : 'all checks passed');
  process.exit(fails ? 1 : 0);
})();
