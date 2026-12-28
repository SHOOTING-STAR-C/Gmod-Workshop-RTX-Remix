-- Map selection and the diagnostics close button live in the menu realm.
-- Hiding either is confined to this process, including across HTML reloads.
if not MENU_DLL or NativeLoaderMapRenderer then return end

local menu, hidden = {}, {}
NativeLoaderMapRenderer = menu
local function home()
    return not IsInGame() and not IsInLoading() and IsValid(pnlMainMenu) and pnlMainMenu.Call
end
local function control()
    return nlengineguard and nlengineguard.LaunchRTXV1
end

-- The HTML page uses fixed calls with booleans only. Neither selection invokes
-- a map command. Start New Game and the other menu routes work as usual.
local PAGE = [=[
(function () {
  if (!document.body || window.NativeLoaderMapSettings) return;
  function node(tag, parent, name) {
    var el = document.createElement(tag);
    el.className = name;
    parent.appendChild(el);
    return el;
  }
  var style = node('style', document.head, '');
  style.textContent =
    '#native-loader-diagnostics.nl-closed{display:none!important}' +
    '#native-loader-diagnostics strong{padding-right:26px}' +
    '#native-loader-diagnostics .nl-hide,#nl-renderer .nl-hide{position:absolute;top:5px;right:6px;width:28px;height:28px;margin:0;padding:0;border:0;border-radius:4px;background:transparent;color:#c6d3e3;font:21px/27px Arial,sans-serif;cursor:pointer}' +
    '#native-loader-diagnostics .nl-hide:hover,#nl-renderer .nl-hide:hover{color:white;background:#445568}' +
    '#nl-renderer{position:fixed;box-sizing:border-box;z-index:40;right:18px;bottom:82px;width:430px;max-width:42vw;padding:13px 15px 14px;background:rgba(16,23,32,.94);border:1px solid #518fc8;border-radius:6px;color:#fff;font:14px/1.4 Arial,sans-serif}' +
    '#nl-renderer .nl-title{font-size:16px;font-weight:bold;padding-right:23px}' +
    '#nl-renderer .nl-modes{display:flex;background:#101820;border:1px solid #435870;border-radius:5px;padding:3px;margin:10px 0 9px}' +
    '#nl-renderer .nl-mode{flex:1;margin:0;padding:8px 3px;min-width:0;cursor:pointer;font:bold 14px Arial,sans-serif;color:#c3d2e1;border:0;background:transparent;border-radius:3px}' +
    '#nl-renderer .nl-mode:hover{background:#263b52;color:#fff}' +
    '#nl-renderer .nl-mode[aria-pressed=true]{background:#126ac2;color:#fff}' +
    '#nl-renderer .nl-note{color:#c2d1e0;font-size:13px}' +
    '@media(min-width:2500px){#nl-renderer{padding:16px 18px}#nl-renderer .nl-mode,#nl-renderer .nl-note{font-size:16px}#nl-renderer .nl-title{font-size:19px}}';
  var panel = node('section', document.body, '');
  panel.id = 'nl-renderer';
  panel.style.display = 'none';
  function button(parent, name, call) {
    var item = node('button', parent, name);
    item.type = 'button';
    item.onclick = function (ev) {
      ev.preventDefault();
      ev.stopPropagation();
      if (window.lua && window.lua.Run) window.lua.Run(call);
    };
    return item;
  }
  var title = node('div', panel, 'nl-title');
  var close = button(panel, 'nl-hide', 'NativeLoaderMapRenderer.Hide(false)');
  close.textContent = '×';
  var modes = node('div', panel, 'nl-modes');
  var rtx = button(modes, 'nl-mode', 'NativeLoaderMapRenderer.Choose(true)');
  var source = button(modes, 'nl-mode', 'NativeLoaderMapRenderer.Choose(false)');
  var note = node('div', panel, 'nl-note');
  rtx.textContent = 'RTX Remix';
  function label(item, text) {
    item.title = text;
    item.setAttribute('aria-label', text);
  }
  var data;
  function place() {
    var hash = window.location.hash;
    var home = window.gScope && !window.gScope.InGame && (!hash || hash === '#/' || hash === '#');
    var debug = document.getElementById('native-loader-diagnostics');
    if (!data) return;
    if (debug) {
      if (!debug.nlClose) {
        debug.nlClose = button(debug, 'nl-hide', 'NativeLoaderMapRenderer.Hide(true)');
        debug.nlClose.textContent = '×';
      }
      label(debug.nlClose, data.hide);
      if (data.debugHidden) debug.classList.add('nl-closed');
    }
    if (!home || data.hidden || !data.available) { panel.style.display = 'none'; return; }
    panel.style.display = 'block';
    var right = 18, bottom = 82;
    if (debug && !data.debugHidden && debug.offsetHeight) {
      var rect = debug.getBoundingClientRect();
      right = Math.max(18, window.innerWidth - rect.right);
      bottom = window.innerHeight - rect.top + 10;
      // Leave the news and the normal menu links accessible on shorter screens.
      if (rect.top - panel.offsetHeight < 300 && rect.left > panel.offsetWidth + 245) {
        right = window.innerWidth - rect.left + 10;
        bottom = 82;
      }
    }
    panel.style.right = right + 'px';
    panel.style.bottom = bottom + 'px';
  }
  window.NativeLoaderMapSettings = function (state) {
    data = state;
    title.textContent = state.title;
    source.textContent = state.source;
    note.textContent = state.note;
    label(close, state.hide);
    rtx.setAttribute('aria-pressed', String(!!state.rtx));
    source.setAttribute('aria-pressed', String(!state.rtx));
    place();
  };
  window.addEventListener('hashchange', place);
  window.addEventListener('resize', place);
  window.setInterval(place, 500);
})();
]=]

local lastPanel, lastState
local function refresh(force)
    if not home() then lastPanel = nil return end
    local html = pnlMainMenu.HTML
    if IsValid(html) and isfunction(html.IsLoading) and html:IsLoading() then lastPanel = nil return end
    local selectRTX = control()
    local rtx
    if isfunction(selectRTX) then rtx = selectRTX() end
    local L = NativeLoaderLoadStatus and NativeLoaderLoadStatus.Translate or function(s) return s end
    local state = util.TableToJSON({
        available = isbool(rtx), rtx = rtx, hidden = hidden.renderer, debugHidden = hidden.debug,
        title = L("Map renderer"), source = L("Vanilla (Source)"),
        hide = L("Hide until the next launch"),
        note = L("Switch in game from Q > RTX Remix. Upscaling and frame generation work in both modes."),
    })
    if force or lastPanel ~= pnlMainMenu or lastState ~= state then
        pnlMainMenu:Call(PAGE .. "window.NativeLoaderMapSettings && window.NativeLoaderMapSettings(" .. state .. ")")
        lastPanel, lastState = pnlMainMenu, state
    else
        pnlMainMenu:Call("if (!window.NativeLoaderMapSettings && window.lua) window.lua.Run('NativeLoaderMapRenderer.Install()')")
    end
end
function menu.Install() refresh(true) end
function menu.Choose(rtx)
    if not home() or not isbool(rtx) or not isfunction(control()) then return end
    control()(rtx)
    refresh(true)
end
function menu.Hide(debug)
    if not home() or not isbool(debug) then return end
    hidden[debug and "debug" or "renderer"] = true
    refresh(true)
end
timer.Create("NativeLoaderMapRenderer", 1, 0, refresh)
