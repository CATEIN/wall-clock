// Settings for the Pebble phone app. The page (settings/page.html, packed into settings_page.js by
// tools/build_settings_page.py) is opened as a self-contained data: URL with the saved settings,
// the defaults and the watch's platform (for its live preview). Its choices come back through
// "pebblejs://close#" and are sent to the watch, which keeps them.
//   WALL, RIM, FACE, MARKS, HANDS, SECOND   colours as Pebble GColor argb bytes
//   YAW, PITCH       viewing angle in degrees, -70..70 (positive: from the right / from above)
//   ZOOM             clock size in percent, 50..150
//   PAN_X, PAN_Y     clock position in percent of the screen, -40..40 (positive: right / up)
//   PERSPECTIVE      1 (flat) .. 10 (strong)
//   NUMERALS         0 none, 1 12/3/6/9, 2 all
//   TICKS, SECONDS, SHADOW   1 on, 0 off
//   SHUFFLE_EVERY    minutes between shuffles: 0 off, 1, 5, 30, 60
//   SHUFFLE_WHAT     bits: 1 angle, 2 size, 4 position, 8 perspective, 16 colours
//   YAW_MIN .. PERSP_MAX   the range each shuffled value is picked from
//   PRESETS          bit i: colour preset i can be picked (the list is in main.c and the page)

var PAGE = require('./settings_page');

var STORAGE_KEY = 'settings';
var COLOR_KEYS = ['wall', 'rim', 'face', 'marks', 'hands', 'second'];
var RANGES = {
  yaw: [-70, 70], pitch: [-70, 70], zoom: [50, 150], pan_x: [-40, 40], pan_y: [-40, 40],
  persp: [1, 10], numerals: [0, 2], shuffle_what: [0, 31],
  yaw_min: [-70, 70], yaw_max: [-70, 70], pitch_min: [-70, 70], pitch_max: [-70, 70],
  zoom_min: [50, 150], zoom_max: [50, 150], pan_x_min: [-40, 40], pan_x_max: [-40, 40],
  pan_y_min: [-40, 40], pan_y_max: [-40, 40], persp_min: [1, 10], persp_max: [1, 10]
};
var PAIRS = ['yaw', 'pitch', 'zoom', 'pan_x', 'pan_y', 'persp'];
var EVERY = [0, 1, 5, 30, 60];
var FLAGS = ['ticks', 'seconds', 'shadow'];

function platform() {
  var info = Pebble.getActiveWatchInfo && Pebble.getActiveWatchInfo();
  return (info && info.platform) || 'emery';
}

function isColor() {
  return ['diorite', 'flint', 'aplite'].indexOf(platform()) < 0;
}

function allPresets() {
  return isColor() ? 63 : 3;  // 6 colour presets, or 2 black and white ones
}

function defaults() {
  var color = isColor();
  return {
    wall: color ? 0xEF : 0xFF, rim: 0xC0, face: 0xFF, marks: 0xC0, hands: 0xC0,
    second: color ? 0xF0 : 0xC0,
    yaw: 30, pitch: 12, zoom: 100, pan_x: 0, pan_y: 0, persp: 5,
    numerals: 2, ticks: true, seconds: false, shadow: true,
    shuffle_every: 5, shuffle_what: 31,
    yaw_min: -50, yaw_max: 50, pitch_min: -30, pitch_max: 30, zoom_min: 70, zoom_max: 110,
    pan_x_min: -15, pan_x_max: 15, pan_y_min: -15, pan_y_max: 15, persp_min: 3, persp_max: 8,
    presets: allPresets()
  };
}

function clean(s) {
  var d = defaults(), out = {};
  s = s || {};
  COLOR_KEYS.forEach(function(k) {
    var v = Math.round(Number(s[k]));
    out[k] = v >= 0xC0 && v <= 0xFF ? v : d[k];
  });
  Object.keys(RANGES).forEach(function(k) {
    var v = Math.round(Number(s[k]));
    out[k] = isNaN(v) ? d[k] : Math.max(RANGES[k][0], Math.min(RANGES[k][1], v));
  });
  FLAGS.forEach(function(k) { out[k] = s[k] === undefined ? d[k] : !!s[k]; });
  PAIRS.forEach(function(k) {  // each range low to high
    var lo = out[k + '_min'], hi = out[k + '_max'];
    out[k + '_min'] = Math.min(lo, hi);
    out[k + '_max'] = Math.max(lo, hi);
  });
  var every = s.shuffle_every === undefined ? d.shuffle_every : Number(s.shuffle_every);
  out.shuffle_every = EVERY.indexOf(every) >= 0 ? every : d.shuffle_every;
  var presets = Math.round(Number(s.presets)) & allPresets();
  out.presets = presets || allPresets();
  return out;
}

function loadSettings() {
  try {
    return clean(JSON.parse(localStorage.getItem(STORAGE_KEY)));
  } catch (err) {
    return clean(null);
  }
}

function page(settings) {
  var html = PAGE
    .replace('__SETTINGS__', function() { return JSON.stringify(settings); })
    .replace('__DEFAULTS__', function() { return JSON.stringify(defaults()); })
    .replace('__PLATFORM__', function() { return JSON.stringify(platform()); });
  return 'data:text/html;charset=utf-8,' + encodeURIComponent(html);
}

function send(s) {
  Pebble.sendAppMessage({
    WALL: s.wall, RIM: s.rim, FACE: s.face, MARKS: s.marks, HANDS: s.hands, SECOND: s.second,
    YAW: s.yaw, PITCH: s.pitch, ZOOM: s.zoom, PAN_X: s.pan_x, PAN_Y: s.pan_y,
    PERSPECTIVE: s.persp, NUMERALS: s.numerals,
    TICKS: s.ticks ? 1 : 0, SECONDS: s.seconds ? 1 : 0, SHADOW: s.shadow ? 1 : 0,
    SHUFFLE_EVERY: s.shuffle_every, SHUFFLE_WHAT: s.shuffle_what,
    YAW_MIN: s.yaw_min, YAW_MAX: s.yaw_max, PITCH_MIN: s.pitch_min, PITCH_MAX: s.pitch_max,
    ZOOM_MIN: s.zoom_min, ZOOM_MAX: s.zoom_max, PAN_X_MIN: s.pan_x_min, PAN_X_MAX: s.pan_x_max,
    PAN_Y_MIN: s.pan_y_min, PAN_Y_MAX: s.pan_y_max, PERSP_MIN: s.persp_min,
    PERSP_MAX: s.persp_max, PRESETS: s.presets
  }, null, function() {
    console.log('Could not send settings to the watch');
  });
}

Pebble.addEventListener('showConfiguration', function() {
  Pebble.openURL(page(loadSettings()));
});

Pebble.addEventListener('webviewclosed', function(e) {
  if (!e.response) return;  // closed without saving
  var chosen;
  try {
    chosen = JSON.parse(decodeURIComponent(e.response));
  } catch (err) {
    console.log('Bad settings response: ' + e.response);
    return;
  }
  var settings = clean(chosen);
  localStorage.setItem(STORAGE_KEY, JSON.stringify(settings));
  send(settings);
});
