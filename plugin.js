// Hubitat Control's read-only plugin. Shares Hubitat devices with watchfaces, apps and Index.
//
// It has no actions, so nothing here can switch, open or unlock anything.
//
// Settings are the watch app's own: a pbw's plugin and PKJS share localStorage, so the hub URLs
// entered on the app's settings page are read from 'clay-settings' as they are.
//
// Rules this file must keep:
//   - It never probes a network. A watchface can keep a source open all day, so a background
//     refresh must not knock on a private address wherever the phone happens to be. Local is used
//     only while the app has recently confirmed the hub is there; otherwise Cloud, or nothing.
//   - The token never travels over plain HTTP to anything but a private address.
//   - Every request starts this script afresh, so anything to remember goes in localStorage.
//   - No setTimeout, setInterval or XMLHttpRequest: the phone removes them from plugins, and using
//     one throws. The emulator still has them, so a mistake here only shows on a real phone.

var SETTINGS_KEY = 'clay-settings';
var HOME_KEY = 'hubitat-home-verdict';     // written by the app's token-free probe
var CACHE_KEY = 'hubitat-plugin-cache';
var BACKOFF_KEY = 'hubitat-plugin-attempts';

var HOME_TTL_MS = 5 * 60 * 1000;           // same as the app's own verdict
var CACHE_MS = 30 * 1000;                  // several faces or items share one hub read
var FAILURE_LIMIT = 3;
var COOLDOWN_MS = 15 * 60 * 1000;
var REFRESH_MS = 5 * 60 * 1000;            // matches suggestedRefreshIntervalSec

// ---------------------------------------------------------------- storage

function load(key) {
  try { return JSON.parse(localStorage.getItem(key)) || {}; } catch (e) { return {}; }
}

function save(key, value) {
  try { localStorage.setItem(key, JSON.stringify(value)); } catch (e) { /* not worth failing for */ }
}

function fault(code, message) {
  var error = new Error(message);
  error.code = code;
  return error;
}

// ---------------------------------------------------------------- hub address

function splitUrl(raw) {
  raw = String(raw || '').trim();
  if (!raw) return null;
  var match = raw.match(/[?&]access_token=([^&\s]+)/i);
  var base = raw.split('?')[0].replace(/\/devices(\/.*)?$/i, '').replace(/\/+$/, '');
  return { base: base, token: match ? match[1] : '' };
}

function isPrivateHost(host) {
  if (/^(localhost|[^.:]+)$/.test(host) || /\.(local|lan|home|internal)$/.test(host)) return true;
  var m = host.match(/^(\d+)\.(\d+)\.\d+\.\d+$/);
  if (!m) return false;
  var a = Number(m[1]);
  var b = Number(m[2]);
  return a === 10 || a === 127 || (a === 192 && b === 168) ||
    (a === 172 && b >= 16 && b <= 31) || (a === 169 && b === 254);
}

/** { base, token } for a URL that is safe to send the token to, else null. */
function endpoint(raw) {
  var parts = splitUrl(raw);
  if (!parts || !parts.token) return null;
  var m = parts.base.match(/^(https?):\/\/([^\/:@]+)(?::\d+)?(?:\/|$)/i);
  if (!m) return null;
  if (m[1].toLowerCase() === 'http' && !isPrivateHost(m[2].toLowerCase())) return null;
  return parts;
}

/** The endpoint this read may use. Throws rather than guess. */
function route(settings) {
  var local = endpoint(settings.HubLocalUrl);
  var cloudOn = settings.HubCloudAvailable === undefined || !!settings.HubCloudAvailable;
  var cloud = cloudOn ? endpoint(settings.HubCloudUrl) : null;
  if (!local && !cloud) throw fault('AUTH_REQUIRED', 'Set up your hub in Hubitat Control settings.');

  var verdict = load(HOME_KEY);
  var age = Date.now() - (verdict.at || 0);
  var home = verdict.home === true && local && verdict.base === local.base &&
    age >= 0 && age < HOME_TTL_MS;

  if (home) return local;
  if (cloud) return cloud;
  throw fault('PLUGIN_UNAVAILABLE', 'Not confirmed at home. Open Hubitat Control to check.');
}

// ---------------------------------------------------------------- hub read

async function fetchDevices(settings) {
  var ep = route(settings);

  var cached = load(CACHE_KEY);
  var age = Date.now() - (cached.at || 0);
  if (cached.base === ep.base && Array.isArray(cached.devices) && age >= 0 && age < CACHE_MS)
    return cached.devices;

  var backoff = load(BACKOFF_KEY);
  if (Date.now() < (backoff.until || 0) && backoff.until - Date.now() <= COOLDOWN_MS)
    throw fault('PLUGIN_UNAVAILABLE', 'Hub unreachable, trying again later.');

  // Counted as a failure until the hub answers: the host ends a hung request at 20 s along with
  // this script, so there is no chance to count it afterwards.
  var failures = (backoff.failures || 0) + 1;
  save(BACKOFF_KEY, failures >= FAILURE_LIMIT
    ? { failures: 0, until: Date.now() + COOLDOWN_MS } : { failures: failures });

  var status, body;
  try {
    var response = await fetch(ep.base + '/devices/all?access_token=' + ep.token);
    status = response.status;
    body = await response.text();
  } catch (e) {
    // The error text could hold the URL, and so the token: never pass it on or log it.
    if (e && e.name === 'NotAllowedError') {
      save(BACKOFF_KEY, {});   // Pebble refused before anything was sent
      throw fault('PERMISSION_DENIED', 'Allow Hubitat Control network access in the Pebble app.');
    }
    throw fault('PLUGIN_UNAVAILABLE', 'Hub unreachable.');
  }
  save(BACKOFF_KEY, {});

  if (status === 401 || status === 403) throw fault('AUTH_REQUIRED', 'The hub refused the access token.');
  if (status < 200 || status >= 300) throw fault('PLUGIN_UNAVAILABLE', 'Hub returned ' + status + '.');
  var data;
  try { data = JSON.parse(body); } catch (e) { data = null; }
  if (!Array.isArray(data)) throw fault('PLUGIN_UNAVAILABLE', 'Unreadable hub reply.');

  var devices = data.map(normalise).filter(Boolean);
  save(CACHE_KEY, { at: Date.now(), base: ep.base, devices: devices });
  return devices;
}

/** A plain switch may be a fan or a coffee maker, so it counts only if something says light. */
function isLight(type, caps, name) {
  if (type !== 'light' && type !== 'switch') return false;
  if (caps.light || caps.bulb || caps.colorcontrol || caps.colortemperature) return true;
  if (/light|lamp|bulb/i.test(name)) return true;
  return type === 'light' && !caps.fancontrol;
}

/** One Maker API device, cut down to what the sources use. */
function normalise(raw) {
  if (!raw || raw.id === undefined || raw.id === null) return null;
  var caps = {};
  (raw.capabilities || []).forEach(function (c) { if (typeof c === 'string') caps[c.toLowerCase()] = true; });
  var attrs = {};
  if (Array.isArray(raw.attributes)) {
    // The hub can repeat a name with a null beside the real reading.
    raw.attributes.forEach(function (a) {
      if (a && a.name && (attrs[a.name] == null || a.currentValue != null)) attrs[a.name] = a.currentValue;
    });
  } else {
    Object.keys(raw.attributes || {}).forEach(function (k) { attrs[k] = raw.attributes[k]; });
  }

  var type = null;
  if (caps.lock) type = 'lock';
  else if (caps.garagedoorcontrol || caps.doorcontrol) type = 'door';
  else if (caps.windowshade) type = 'cover';
  else if (caps.audiovolume || (caps.musicplayer && attrs.volume != null)) type = 'speaker';
  else if (caps.switchlevel) type = 'light';
  else if (caps['switch']) type = 'switch';
  var name = String(raw.label || raw.name || 'Device ' + raw.id).trim();
  return {
    id: String(raw.id),
    name: name,
    light: isLight(type, caps, name),
    room: raw.room ? String(raw.room) : null,
    type: type,
    attrs: attrs
  };
}

// ---------------------------------------------------------------- shapes

function text(value) { return { shortText: { text: String(value) } }; }
function flag(value, yes, no) { return { boolean: { value: value }, shortText: { text: value ? yes : no } }; }

function percent(value) {
  var n = parseInt(value, 10);
  if (isNaN(n)) return null;
  n = Math.max(0, Math.min(100, n));
  return { numericValue: { value: n, unit: '%', min: 0, max: 100 }, shortText: { text: n + '%' } };
}

/** Adds a property only when there is a reading: a missing one means "not known". */
function put(properties, name, value) { if (value) properties[name] = value; }

function deviceInstance(d) {
  var a = d.attrs;
  var p = { name: text(d.name), type: text(d.type) };
  if (d.room) p.room = text(d.room);

  if (d.type === 'lock') {
    // Jammed or unknown is neither locked nor unlocked, so it has no reading.
    if (a.lock === 'locked' || a.lock === 'unlocked') p.locked = flag(a.lock === 'locked', 'Locked', 'Open');
  } else if (d.type === 'door' || d.type === 'cover') {
    var s = String((d.type === 'door' ? a.door : a.windowShade) || '').toLowerCase();
    if (s === 'closed') p.on = flag(false, 'Open', 'Closed');
    else if (s.indexOf('open') === 0 || s.indexOf('partial') === 0 || s === 'closing') p.on = flag(true, 'Open', 'Closed');
    if (d.type === 'cover') put(p, 'position', percent(a.position));
  } else {
    if (a['switch'] === 'on' || a['switch'] === 'off') p.on = flag(a['switch'] === 'on', 'On', 'Off');
    if (d.type === 'light') put(p, 'brightness', a['switch'] === 'off' ? percent(0) : percent(a.level));
    if (d.type === 'speaker') {
      put(p, 'volume', percent(a.volume));
      if (a.mute === 'muted' || a.mute === 'unmuted') p.muted = flag(a.mute === 'muted', 'Muted', 'Sound');
    }
  }
  return { instanceId: d.id, properties: p };
}

function measure(unit, digits) {
  return function (value) {
    var n = parseFloat(value);
    if (isNaN(n)) return null;
    var scale = Math.pow(10, digits);
    n = Math.round(n * scale) / scale;
    return { numericValue: { value: n, unit: unit }, shortText: { text: n + unit } };
  };
}

function either(yes, yesText, no, noText) {
  return function (value) {
    if (value === yes) return flag(true, yesText, noText);
    if (value === no) return flag(false, yesText, noText);
    return null;
  };
}

// [attribute, kind, reading], in the order a multi-sensor lists them.
var SENSORS = [
  ['temperature', 'temperature', measure('°', 1)],
  ['humidity', 'humidity', measure('%', 0)],
  ['contact', 'door', either('open', 'Open', 'closed', 'Closed')],
  ['motion', 'motion', either('active', 'Motion', 'inactive', 'Clear')],
  ['presence', 'presence', either('present', 'Home', 'not present', 'Away')],
  ['water', 'moisture', either('wet', 'Wet', 'dry', 'Dry')],
  ['smoke', 'smoke', either('detected', 'Smoke', 'clear', 'Clear')],
  ['carbonMonoxide', 'carbon_monoxide', either('detected', 'CO', 'clear', 'Clear')],
  ['illuminance', 'illuminance', measure('lx', 0)],
  ['power', 'power', measure('W', 0)],
  ['battery', 'battery', measure('%', 0)]
];

function sensorInstances(d) {
  var out = [];
  SENSORS.forEach(function (s) {
    var value = d.attrs[s[0]] == null ? null : s[2](d.attrs[s[0]]);
    if (!value) return;
    var p = { name: text(d.name), kind: text(s[1]), value: value };
    if (d.room) p.room = text(d.room);
    out.push({ instanceId: d.id + ':' + s[0], properties: p });
  });
  return out;
}

/** Several lights as one reading, e.g. "3 on". Lights that report nothing are not counted. */
function lightSummary(id, name, lights) {
  var known = lights.filter(function (d) { return d.attrs['switch'] === 'on' || d.attrs['switch'] === 'off'; });
  var on = known.filter(function (d) { return d.attrs['switch'] === 'on'; }).length;
  var p = { name: text(name) };
  if (known.length) p.on = flag(on > 0, on + ' on', 'All off');
  return { instanceId: id, properties: p };
}

function roomInstances(lights) {
  var rooms = {};
  lights.forEach(function (d) { if (d.room) (rooms[d.room] = rooms[d.room] || []).push(d); });
  return Object.keys(rooms).sort().map(function (room) { return lightSummary(room, room, rooms[room]); });
}

// ---------------------------------------------------------------- sources

var ITEMS = ['device', 'sensor', 'home_lights', 'room_lights'];

function byName(a, b) {
  var x = a.name.toLowerCase();
  var y = b.name.toLowerCase();
  return x < y ? -1 : x > y ? 1 : 0;
}

Pebble.registerSourceHandler(async function (request, respond) {
  if (request.category !== 'home' || ITEMS.indexOf(request.item) < 0) {
    respond.error('INVALID_REQUEST', 'No such source.');
    return;
  }
  try {
    var devices = (await fetchDevices(load(SETTINGS_KEY))).slice().sort(byName);
    var instances = [];
    var lights = devices.filter(function (d) { return d.light; });
    if (request.item === 'home_lights') instances = [lightSummary('home', 'Lights', lights)];
    else if (request.item === 'room_lights') instances = roomInstances(lights);
    else devices.forEach(function (d) {
      if (request.item === 'sensor') instances = instances.concat(sensorInstances(d));
      else if (d.type) instances.push(deviceInstance(d));
    });
    instances = instances.slice(0, request.limit || 100);
    console.log('home/' + request.item + ': ' + instances.length + ' instances');
    respond.data({ validUntilMs: Date.now() + REFRESH_MS, instances: instances });
  } catch (e) {
    console.warn('home/' + request.item + ' failed: ' + (e.code || 'UNKNOWN'));
    respond.error(e.code || 'UNKNOWN', e.code ? e.message : 'Could not read the hub.');
  }
});
