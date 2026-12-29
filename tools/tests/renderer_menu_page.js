// Runs the page's half of the Map renderer panel (the PAGE string of companion/nativeloader/lua/nativeloader/menu/
// renderer.lua) against a mocked home page: where the panel goes beside the loader's diagnostics, the notices in the news
// column, the news and the menu's links, what its buttons ask for, and that the page keeps no timer.
// Usage: node renderer_menu_page.js <renderer.lua>. Prints PASS lines; exits 1 on a failure. See the adjacent .md.
'use strict';
const fs = require('fs');
const vm = require('vm');

const lua = fs.readFileSync(process.argv[2], 'utf8');
const start = lua.indexOf('local PAGE = [=['), end = lua.indexOf(']=]', start);
if (start < 0 || end < 0) throw new Error('PAGE not found');
const page = lua.slice(start + 'local PAGE = [=['.length, end);

function check(condition, what) { if (!condition) { console.error('FAIL ' + what); process.exit(1); } }

// Sizes as the game's own page had them in a browser on 28 December 2026: a box is {left, top, width, height}.
class Element {
  constructor(tag, doc) {
    this.tagName = tag.toUpperCase(); this.doc = doc; this.children = []; this.parentNode = null; this.style = {};
    this.attributes = {}; this.className = ''; this.id = ''; this.textContent = ''; this.box = null; this.type = '';
    const self = this;
    this.classList = { add(name) { if (!self.className.split(' ').includes(name)) self.className = (self.className + ' ' + name).trim(); } };
  }
  set innerHTML(value) { throw new Error('innerHTML must not be used'); }
  setAttribute(name, value) { this.attributes[name] = String(value); }
  appendChild(child) { child.parentNode = this; this.children.push(child); return child; }
  all() { return [this].concat(...this.children.map((c) => c.all())); }
  hidden() { return this.style.display === 'none' || this.className.split(' ').includes('nl-closed'); }
  measure() {
    if (this.hidden()) return { left: 0, top: 0, width: 0, height: 0 };
    if (this.box) return this.box;
    if (this.id !== 'nl-renderer') return { left: 0, top: 0, width: 100, height: 20 };
    const win = this.doc.win, width = Math.min(parseFloat(this.style.width) || 430, win.innerWidth * 0.42);
    const height = width < 300 ? 185 : 147, right = parseFloat(this.style.right || 18), bottom = parseFloat(this.style.bottom || 82);
    return { left: win.innerWidth - right - width, top: win.innerHeight - bottom - height, width, height };
  }
  get offsetWidth() { return this.measure().width; }
  get offsetHeight() { return this.measure().height; }
  getBoundingClientRect() { const m = this.measure(); return { left: m.left, top: m.top, right: m.left + m.width, bottom: m.top + m.height }; }
}

function makePage(width, height, options) {
  options = options || {};
  const runs = [], listeners = {}, doc = {};
  doc.body = new Element('body', doc); doc.head = new Element('head', doc);
  doc.createElement = (tag) => new Element(tag, doc);
  const named = {};
  doc.getElementById = (id) => doc.body.all().find((e) => e.id === id) || null;
  doc.querySelector = (selector) => named[selector] || null;
  const win = {
    document: doc, innerWidth: width, innerHeight: height, location: { hash: '#/' }, gScope: { InGame: false },
    lua: { Run(call) { runs.push(call); } }, JSON,
    addEventListener(event, fn) { (listeners[event] = listeners[event] || []).push(fn); },
    setInterval() { throw new Error('the page has no timer'); }, setTimeout() { throw new Error('the page has no timer'); },
  };
  win.window = win; doc.win = win;
  function put(id, left, top, w, h) {
    const e = doc.createElement('section'); e.id = id; e.box = { left, top, width: w, height: h };
    return doc.body.appendChild(e);
  }
  const news = new Element('div', doc); news.box = { left: width - 562, top: 75, width: 512, height: 256 }; named['.news_item'] = news;
  const menu = new Element('ul', doc); menu.box = { left: 70, top: 73, width: 280, height: 410 }; named['.options ul'] = menu;
  const context = vm.createContext(win);
  vm.runInContext(page, context);
  const panel = doc.getElementById('nl-renderer');
  const state = (extra) => Object.assign({ available: true, restart: false, rtx: true, hidden: false, debugHidden: false,
    title: 'Map renderer', source: 'Vanilla (Source)', hide: 'Hide', note: 'Note' }, extra || {});
  return { win, doc, runs, listeners, context, panel, put, news, menu, state,
    set: (extra) => win.NativeLoaderMapSettings.set(state(extra)),
    diagnostics: () => put('native-loader-diagnostics', width - 448, height - 82 - 267, 430, 267),
    update: () => put('native-loader-update-notice', width - 562, 353, 512, 250),
    branch: () => put('native-loader-branch-notice', width - 932, 353, 882, 270) };
}
function apart(a, b) { a = a.getBoundingClientRect(); b = b.getBoundingClientRect(); return a.right <= b.left || b.right <= a.left || a.bottom <= b.top || b.bottom <= a.top; }

{ // Beside every box of the home page, at the sizes of real screens.
  for (const [w, h] of [[1280, 720], [1366, 768], [1600, 900], [1920, 1080], [2560, 1440], [3840, 2160]]) {
    for (const notice of ['', 'update', 'branch']) {
      for (const closed of [false, true]) {
        const p = makePage(w, h), debug = p.diagnostics(), box = notice ? p[notice]() : null;
        p.set({ debugHidden: closed });
        const at = w + 'x' + h + (notice ? ' with the ' + notice + ' notice' : '') + (closed ? ' without diagnostics' : '');
        check(p.panel.style.display === 'block' && p.panel.style.zIndex === '', at + ': no place found');
        for (const other of [closed ? null : debug, box, p.news, p.menu])
          check(!other || apart(p.panel, other), at + ': over ' + (other && (other.id || other.tagName)));
        const r = p.panel.getBoundingClientRect();
        check(r.left >= 0 && r.top >= 0 && r.right <= w && r.bottom <= h, at + ': outside the window');
      }
    }
  }
  console.log('PASS place');
}
{ // It moves out of the way of a notice that comes later, and back.
  const p = makePage(1600, 900), debug = p.diagnostics();
  p.set();
  const before = JSON.stringify(p.panel.getBoundingClientRect());
  const box = p.update();
  p.win.NativeLoaderMapSettings.place();
  check(apart(p.panel, box) && apart(p.panel, debug), 'under the late notice');
  box.style.display = 'none';
  p.listeners.resize.forEach((fn) => fn());
  check(JSON.stringify(p.panel.getBoundingClientRect()) === before, 'not back after the notice went');
  console.log('PASS moves');
}
{ // The menu's links are longer in some languages. None of them is covered.
  const p = makePage(1366, 768);
  p.diagnostics(); p.branch(); p.menu.box = { left: 70, top: 73, width: 280, height: 600 };
  p.set();
  check(apart(p.panel, p.menu), 'over the links of the menu');
  console.log('PASS links');
}
{ // No free place: over the game's news first, and never under a notice (z-index 42).
  const p = makePage(1024, 768), debug = p.diagnostics(), box = p.branch();
  p.set();
  check(!apart(p.panel, p.news) && apart(p.panel, box) && apart(p.panel, debug) && apart(p.panel, p.menu), 'not over the news alone');
  check(Number(p.panel.style.zIndex) > 42, 'under a notice');
  p.news.box = null; p.news.style.display = 'none';
  p.win.NativeLoaderMapSettings.place();
  check(Number(p.panel.style.zIndex) > 42 && apart(p.panel, p.menu), 'over the links of the menu');
  p.menu.box = { left: 0, top: 0, width: 1024, height: 768 };
  p.win.NativeLoaderMapSettings.place();
  check(!p.panel.hidden() && Number(p.panel.style.zIndex) > 42, 'gone where nothing is free');
  console.log('PASS crowded');
}
{ // The buttons ask for fixed things, and the choice shows.
  const p = makePage(1920, 1080);
  const debug = p.diagnostics();
  p.set();
  const buttons = p.panel.all().filter((e) => e.tagName === 'BUTTON');
  const event = { preventDefault() {}, stopPropagation() {} };
  check(buttons.length === 3 && buttons.every((b) => b.type === 'button'), 'three buttons');
  buttons.forEach((b) => b.onclick(event));
  check(debug.nlClose, 'the diagnostics have no button'); debug.nlClose.onclick(event);
  check(JSON.stringify(p.runs) === JSON.stringify(['NativeLoaderMapRenderer.Hide(false)', 'NativeLoaderMapRenderer.Choose(true)',
    'NativeLoaderMapRenderer.Choose(false)', 'NativeLoaderMapRenderer.Hide(true)']), 'calls ' + JSON.stringify(p.runs));
  check(buttons[1].attributes['aria-pressed'] === 'true' && buttons[2].attributes['aria-pressed'] === 'false', 'RTX not shown as chosen');
  p.set({ rtx: false });
  check(buttons[1].attributes['aria-pressed'] === 'false' && buttons[2].attributes['aria-pressed'] === 'true', 'Source not shown as chosen');
  p.set({ debugHidden: true });
  check(debug.hidden(), 'the diagnostics stay');
  console.log('PASS buttons');
}
{ // Only on the home page, never over a game, and not without a choice to offer.
  const p = makePage(1920, 1080);
  p.set();
  p.win.location.hash = '#/addons/'; p.listeners.hashchange.forEach((fn) => fn());
  check(p.panel.hidden(), 'on another page');
  p.win.location.hash = '#/'; p.listeners.hashchange.forEach((fn) => fn());
  check(!p.panel.hidden(), 'not back at home');
  p.win.gScope.InGame = true; p.win.NativeLoaderMapSettings.place();
  check(p.panel.hidden(), 'over a game');
  p.win.gScope.InGame = false; p.win.NativeLoaderMapSettings.place();
  p.win.NativeLoaderMapSettings.leave();
  check(p.panel.hidden(), 'still there after leaving the menu');
  p.set({ available: false }); check(p.panel.hidden(), 'without a choice');
  p.set({ hidden: true }); check(p.panel.hidden(), 'closed by the player');
  console.log('PASS home');
}
{ // The restart notice uses the same panel without the choice.
  const p = makePage(1920, 1080);
  p.set({ available: false, restart: true, title: 'Restart' });
  check(!p.panel.hidden() && p.panel.className === 'nl-restart', 'no restart notice');
  const style = p.doc.head.all().map((e) => e.textContent).join('');
  check(style.includes('#nl-renderer.nl-restart .nl-modes{display:none}'), 'the notice still offers the renderers');
  p.set();
  check(p.panel.className === '', 'the choice looks like the notice');
  vm.runInContext(page, p.context); // a second time in the same page
  check(p.doc.body.all().filter((e) => e.id === 'nl-renderer').length === 1, 'two panels');
  console.log('PASS restart');
}
