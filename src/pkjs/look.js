// The watch's two themes: what each part of a tile is coloured, and the short
// string that carries the result to the watch. Everything that needs judgement -
// readable text, an icon that shows on its circle - is worked out here, so the
// watch only ever paints what it is told.

// What a tile can be saying, in the order the watch expects.
var STATES = ['on', 'speaker', 'open', 'off', 'sensor'];

var DEFAULTS = {
  hub: { on: '00AA00', speaker: '00AA00', open: 'FF5555', off: 'FFFFFF',
         sensor: 'FFFFFF', gap: 'AAFFAA', pick: '000000', dots: '55AA00',
         circle: 'FFFFFF' },
  gen: { on: 'FFFF00', speaker: '55AAFF', open: 'FFAAAA', off: '555555',
         sensor: '000000', gap: '000000', pick: 'FFFFFF', dots: '000000' }
};

function colourKey(theme, part) { return 'HubCol_' + theme + '_' + part; }
function autoKey(theme) { return 'HubAuto_' + theme; }

// Clay stores a colour as a number, but anything unreadable falls back.
function hex(value, fallback) {
  var n = typeof value === 'number' ? value
        : (/^(#|0x)?[0-9a-f]{6}$/i.test(value || '')
           ? parseInt(String(value).replace(/^(#|0x)/, ''), 16) : NaN);
  if (!(n >= 0 && n <= 0xFFFFFF))
    return fallback;
  return ('00000' + Math.floor(n).toString(16)).slice(-6).toUpperCase();
}

function channel(h, i) { return parseInt(h.substr(i * 2, 2), 16); }

function luminance(h) {
  function part(i) {
    var v = channel(h, i) / 255;
    return v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4);
  }
  return 0.2126 * part(0) + 0.7152 * part(1) + 0.0722 * part(2);
}

function contrast(a, b) {
  var x = luminance(a), y = luminance(b);
  return (Math.max(x, y) + 0.05) / (Math.min(x, y) + 0.05);
}

function readable(h) {
  return contrast(h, '000000') >= contrast(h, 'FFFFFF') ? '000000' : 'FFFFFF';
}

function darker(h) {
  var out = '';
  for (var i = 0; i < 3; i++) {
    var v = channel(h, i);
    out += v > 212 ? 'AA' : (v > 127 ? '55' : '00');
  }
  return out;
}

function circleOn(tile, wanted) {
  if (wanted !== tile)
    return wanted;
  return tile === 'AAAAAA' ? 'FFFFFF' : 'AAAAAA';
}

// One Pebble colour byte: two bits each of opacity, red, green and blue.
function pebbleByte(h) {
  var n = 0xC0;
  for (var i = 0; i < 3; i++)
    n |= Math.round(channel(h, i) / 85) << (4 - 2 * i);
  return n.toString(16).toUpperCase();
}

function themeOf(settings) { return settings.HubTheme === 'gen' ? 'gen' : 'hub'; }

function palette(settings) {
  var theme = themeOf(settings);
  var base = DEFAULTS[theme];
  var automatic = settings[autoKey(theme)] === undefined || !!settings[autoKey(theme)];

  function pick(part, fallback) {
    return hex(settings[colourKey(theme, part)], fallback);
  }

  var p = { theme: theme, bg: [], fg: [], circle: [], ink: [] };
  STATES.forEach(function (state) {
    var bg = pick(state, base[state]);
    var fg = automatic ? readable(bg) : pick(state + 'Text', readable(base[state]));
    // Generic tiles have no circle; their icon sits straight on the tile.
    var circle = theme === 'hub' ? circleOn(bg, pick('circle', base.circle)) : bg;
    var ink = fg;
    if (theme === 'hub')
      ink = contrast(darker(bg), circle) >= 3 ? darker(bg) : readable(circle);
    p.bg.push(bg);
    p.fg.push(fg);
    p.circle.push(circle);
    p.ink.push(ink);
  });
  p.gap = pick('gap', base.gap);
  p.pick = pick('pick', base.pick);
  p.pickInner = readable(p.pick);
  p.dots = pick('dots', base.dots);
  p.dotsInk = readable(p.dots);
  return p;
}

// "H" or "G", then 25 colours as two hex digits each. look.c reads it back.
function encode(settings) {
  var p = palette(settings);
  return (p.theme === 'hub' ? 'H' : 'G') +
    p.bg.concat(p.fg, p.circle, p.ink,
                [p.gap, p.pick, p.pickInner, p.dots, p.dotsInk])
      .map(pebbleByte).join('');
}

module.exports = {
  STATES: STATES,
  DEFAULTS: DEFAULTS,
  colourKey: colourKey,
  autoKey: autoKey,
  readable: readable,
  palette: palette,
  encode: encode
};
