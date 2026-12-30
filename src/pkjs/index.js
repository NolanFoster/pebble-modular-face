// PebbleKit JS for Modular Bento (Manifest v2 Plugins & Complications).
// Discovers installed Pebble plugins via Pebble.enumeratePlugins() using the
// official PebbleOS 2.0 array schema, supports automatic binding via
// preferences/complications and explicit per-slot plugin property subscriptions
// across 2 complication pages (6 slots) + full-screen clock via wrist-flick,
// handles 4-bpp palettized icon/image bitmaps, and falls back gracefully to
// built-in watch sources.

var SLOT_COUNT = 6;
var SLOTS_PER_PAGE = 3;

function defaultSlot() {
  return { mode: 0, style: 0, category: '', item: '', property: '', index: 0, label: '' };
}

var DEFAULT_CONFIG = {
  theme: 0,       // 0=Obsidian Blue, 1=Ultra Orange, 2=Tesla Crimson, 3=Daylight Paper
  layout: 0,      // 0=Bento Pill Tiles, 1=Circular Gauges, 2=Swiss Hairline
  tileBg: 0,      // 0=Outline Only, 1=Borderless Clean, 2=Filled Card
  clockColor: 0,  // 0=Auto (Theme Default), 1..12=custom palette
  colonColor: 0,
  dateColor: 0,
  dateFmt: 0,     // 0=TUE · DEC 30, 1=DEC 30, 2=30 DEC
  flickMode: 0,   // 0=Auto-return 10s, 1=Stay on page, (legacy 2=Off)
  pageTrigger: 0, // 0=Soft Finger Tap, 1=Gentle Wrist Tilt, 2=Auto-Cycle, 3=Hardware Flick, 4=Off
  triggerSens: 1, // 0=Light, 1=Medium, 2=Firm
  slots: [
    defaultSlot(), defaultSlot(), defaultSlot(),
    defaultSlot(), defaultSlot(), defaultSlot()
  ]
};

var COLOR_OPTIONS = [
  { v: 0,  n: 'Auto',       h: '' },
  { v: 1,  n: 'White',      h: '#FFFFFF' },
  { v: 2,  n: 'Light Gray', h: '#AAAAAA' },
  { v: 3,  n: 'Dark Gray',  h: '#555555' },
  { v: 4,  n: 'Black',      h: '#000000' },
  { v: 5,  n: 'Sky Blue',   h: '#55AAFF' },
  { v: 6,  n: 'Cerulean',   h: '#00AAFF' },
  { v: 7,  n: 'Emerald',    h: '#00FF55' },
  { v: 8,  n: 'Mint',       h: '#55FFAA' },
  { v: 9,  n: 'Amber',      h: '#FFAA00' },
  { v: 10, n: 'Orange',     h: '#FF5500' },
  { v: 11, n: 'Crimson',    h: '#FF0055' },
  { v: 12, n: 'Violet',     h: '#AA55FF' }
];

var BUILTIN_LABELS = {
  0: 'Auto (Pebble Complication)',
  1: 'Watch Battery',
  2: 'Steps (Health)',
  3: 'Heart Rate',
  4: 'Week Number',
  5: 'Bluetooth'
};

var STYLE_LABELS = {
  0: 'Auto (Smart)',
  1: 'Icon / Image',
  2: 'Text / Value'
};

var ICONS = {
  NONE: 0,
  BAT: 1,
  BAT_CHARGING: 2,
  WX_SUN: 3,
  WX_PARTLY: 4,
  WX_CLOUD: 5,
  WX_RAIN: 6,
  WX_SNOW: 7,
  WX_STORM: 8,
  BT_ON: 9,
  BT_OFF: 10,
  LOCKED: 11,
  UNLOCKED: 12,
  STEPS: 13,
  HR_ACTIVE: 14,
  HR_IDLE: 15,
  CALENDAR: 16,
  STATE_ON: 17,
  STATE_OFF: 18,
  MUSIC_PLAY: 19,
  MUSIC_PAUSE: 20,
  TREND_UP: 21,
  TREND_DOWN: 22
};

function propTextOf(p) {
  if (!p || typeof p !== 'object') return '';
  if (p.shortText && p.shortText.text != null) return String(p.shortText.text);
  if (p.longText && p.longText.text != null) return String(p.longText.text);
  return '';
}

function inferSlotIcon(category, item, propKey, instance, valueText, pct, propObj) {
  var cat = String(category || '').toLowerCase();
  var key = String(propKey || item || '').toLowerCase();
  var val = String(valueText || '').toLowerCase();
  var props = (instance && instance.properties) || {};

  // Weather condition state icons (even when slot displays temperature)
  if (cat === 'weather' || /temp|weather|cond/.test(key)) {
    var cond = (propTextOf(props.condition) + ' ' + propTextOf(propObj) + ' ' + val).toLowerCase();
    if (/storm|thunder|lightning|tstorm/.test(cond)) return ICONS.WX_STORM;
    if (/snow|sleet|blizz|flurr|ice|hail/.test(cond)) return ICONS.WX_SNOW;
    if (/rain|shower|drizz|precip|wet/.test(cond)) return ICONS.WX_RAIN;
    if (/partly|mostly sunny|scattered|few cloud|broken/.test(cond)) return ICONS.WX_PARTLY;
    if (/cloud|overcast|fog|mist|haze/.test(cond)) return ICONS.WX_CLOUD;
    return ICONS.WX_SUN;
  }

  // Battery with charging detection
  if (/batt|charge/.test(key)) {
    var chObj = props.charging || props.is_charging || props.plugged || null;
    if (chObj && chObj.boolean && chObj.boolean.value === true) return ICONS.BAT_CHARGING;
    if (/charg/.test(val)) return ICONS.BAT_CHARGING;
    return ICONS.BAT;
  }

  // Locks (e.g. Tesla / smart lock)
  if (/lock|door|sentry/.test(key)) {
    if (propObj && propObj.boolean && propObj.boolean.value === false) return ICONS.UNLOCKED;
    if (/unlock|open|off|disarm/.test(val)) return ICONS.UNLOCKED;
    return ICONS.LOCKED;
  }

  // Bluetooth
  if (/bluetooth|^bt$/.test(key)) {
    if (propObj && propObj.boolean && propObj.boolean.value === false) return ICONS.BT_OFF;
    if (/off|disc/.test(val)) return ICONS.BT_OFF;
    return ICONS.BT_ON;
  }

  // Steps & heart rate
  if (/step/.test(key)) return ICONS.STEPS;
  if (/heart|bpm|\bhr\b/.test(key)) {
    return (val === '' || val === '—' || val === '--') ? ICONS.HR_IDLE : ICONS.HR_ACTIVE;
  }

  // Calendar
  if (cat === 'calendar' || /cal|event|start/.test(key)) return ICONS.CALENDAR;

  // Music play / pause
  if (cat === 'music' || /track|playing|artist|music/.test(key)) {
    var plObj = props.playing || null;
    if (plObj && plObj.boolean && plObj.boolean.value === false) return ICONS.MUSIC_PAUSE;
    if (/pause|stop/.test(val)) return ICONS.MUSIC_PAUSE;
    return ICONS.MUSIC_PLAY;
  }

  // Finance / trends
  if (cat === 'finance' || /price|stock|change/.test(key)) {
    var num = propObj && propObj.numericValue && propObj.numericValue.value;
    if ((typeof num === 'number' && num < 0) || /^-/.test(val)) return ICONS.TREND_DOWN;
    if ((typeof num === 'number' && num > 0) || /^\+/.test(val)) return ICONS.TREND_UP;
  }

  // Generic booleans / climate / lights / switches
  if ((propObj && propObj.boolean && propObj.boolean.value != null) ||
      /clim|light|power|switch|\bon\b/.test(key)) {
    if (propObj && propObj.boolean && propObj.boolean.value === true) return ICONS.STATE_ON;
    if (propObj && propObj.boolean && propObj.boolean.value === false) return ICONS.STATE_OFF;
    if (/^on\b|true|active|heat|cool/.test(val)) return ICONS.STATE_ON;
    if (/^off\b|false|idle/.test(val)) return ICONS.STATE_OFF;
  }

  return ICONS.NONE;
}

var activeSubs = [];
var msgQueue = [];
var msgSending = false;
var iconSize = 32;
var sentPixels = ['', '', '', '', '', ''];

function getConfig() {
  try {
    var raw = JSON.parse(localStorage.getItem('modular_cfg') || 'null');
    if (!raw || typeof raw !== 'object') return JSON.parse(JSON.stringify(DEFAULT_CONFIG));
    var slots = [];
    for (var i = 0; i < SLOT_COUNT; i++) {
      var s = (Array.isArray(raw.slots) && raw.slots[i]) || {};
      var idx = parseInt(s.index, 10);
      slots.push({
        mode: Math.max(0, Math.min(5, parseInt(s.mode, 10) || 0)),
        style: Math.max(0, Math.min(2, parseInt(s.style, 10) || 0)),
        category: String(s.category || ''),
        item: String(s.item || ''),
        property: String(s.property || ''),
        index: (!isNaN(idx) && idx >= 0) ? idx : 0,
        label: String(s.label || '').slice(0, 10).toUpperCase()
      });
    }
    var parsedFlick = Math.max(0, Math.min(2, parseInt(raw.flickMode, 10) || 0));
    var hasTrigger = raw.pageTrigger !== undefined && raw.pageTrigger !== null;
    var parsedTrigger = hasTrigger
      ? Math.max(0, Math.min(4, parseInt(raw.pageTrigger, 10) || 0))
      : (parsedFlick === 2 ? 4 : 0);
    var hasSens = raw.triggerSens !== undefined && raw.triggerSens !== null;
    var parsedSens = hasSens
      ? Math.max(0, Math.min(2, parseInt(raw.triggerSens, 10) || 0))
      : 1;
    return {
      theme: Math.max(0, Math.min(3, parseInt(raw.theme, 10) || 0)),
      layout: Math.max(0, Math.min(2, parseInt(raw.layout, 10) || 0)),
      tileBg: Math.max(0, Math.min(2, parseInt(raw.tileBg, 10) || 0)),
      clockColor: Math.max(0, Math.min(12, parseInt(raw.clockColor, 10) || 0)),
      colonColor: Math.max(0, Math.min(12, parseInt(raw.colonColor, 10) || 0)),
      dateColor: Math.max(0, Math.min(12, parseInt(raw.dateColor, 10) || 0)),
      dateFmt: Math.max(0, Math.min(2, parseInt(raw.dateFmt, 10) || 0)),
      flickMode: parsedFlick,
      pageTrigger: parsedTrigger,
      triggerSens: parsedSens,
      slots: slots
    };
  } catch (e) {
    return JSON.parse(JSON.stringify(DEFAULT_CONFIG));
  }
}

function saveConfig(cfg) {
  localStorage.setItem('modular_cfg', JSON.stringify(cfg));
}

function bytesOf(base64) {
  if (!base64) return [];
  var i;
  var out = [];
  if (typeof atob === 'function') {
    var bin = atob(base64);
    for (i = 0; i < bin.length; i++) out.push(bin.charCodeAt(i));
    return out;
  }
  if (typeof Buffer !== 'undefined') {
    var buf = Buffer.from(base64, 'base64');
    for (i = 0; i < buf.length; i++) out.push(buf[i]);
    return out;
  }
  return out;
}

function shortLabelFromKey(key) {
  var k = String(key || '').toLowerCase();
  if (/batt|charge/.test(k)) return 'BAT';
  if (/temp|weather|cond/.test(k)) return 'WX';
  if (/range|mile/.test(k)) return 'RNG';
  if (/step/.test(k)) return 'STP';
  if (/heart|bpm|hr/.test(k)) return 'BPM';
  if (/lock/.test(k)) return 'LCK';
  if (/clim|\bac\b/.test(k)) return 'AC';
  if (/cal|event|start/.test(k)) return 'CAL';
  if (/uv/.test(k)) return 'UV';
  if (/phone/.test(k)) return 'PHN';
  if (/humid/.test(k)) return 'HUM';
  if (/wind/.test(k)) return 'WND';
  if (/rain|precip/.test(k)) return 'POP';
  if (/price|stock/.test(k)) return 'STK';
  if (/track|song|music|title/.test(k)) return 'MUS';
  if (/art|album/.test(k)) return 'ART';
  if (/notif/.test(k)) return 'NTF';
  var cleaned = k.replace(/_/g, ' ').trim();
  if (!cleaned) return 'PLG';
  if (cleaned.length <= 6) return cleaned.toUpperCase();
  return cleaned.replace(/[^a-z0-9]/g, '').slice(0, 4).toUpperCase() || 'PLG';
}

function formatPropName(key) {
  var s = String(key || '').replace(/_/g, ' ').trim();
  if (!s) return 'Value';
  return s.replace(/\b[a-z]/g, function (c) { return c.toUpperCase(); });
}

function formatTimestamp(sec) {
  var n = Number(sec);
  if (isNaN(n)) return '';
  var d = new Date(n * 1000);
  var h = d.getHours();
  var m = d.getMinutes();
  return h + ':' + (m < 10 ? '0' + m : String(m));
}

function hasDrawableShape(shapes) {
  if (!Array.isArray(shapes) || !shapes.length) return true;
  return shapes.some(function (s) { return String(s).indexOf('series.') !== 0; });
}

function shapeBadgeText(shapes) {
  var tags = [];
  (shapes || []).forEach(function (s) {
    if (s === 'icon' || s === 'image') {
      if (tags.indexOf(s === 'image' ? 'img' : 'icon') === -1) {
        tags.push(s === 'image' ? 'img' : 'icon');
      }
    } else if (s === 'numericValue') {
      if (tags.indexOf('num') === -1) tags.push('num');
    } else if (s === 'shortText' || s === 'longText') {
      if (tags.indexOf('text') === -1) tags.push('text');
    } else if (s === 'boolean') {
      if (tags.indexOf('bool') === -1) tags.push('bool');
    } else if (s === 'timestamp') {
      if (tags.indexOf('time') === -1) tags.push('time');
    }
  });
  return tags.length ? ' [' + tags.join(', ') + ']' : '';
}

function declaredShapes(plugins, category, item, property) {
  var out = [];
  (plugins || []).forEach(function (pl) {
    var sources = pl && pl.sources;
    if (Array.isArray(sources)) {
      sources.forEach(function (src) {
        if (!src || src.category !== category) return;
        var items = Array.isArray(src.items) ? src.items : [];
        if (items.indexOf(item) === -1) return;
        var propShapes = src.properties && src.properties[property];
        if (Array.isArray(propShapes)) out = out.concat(propShapes);
      });
    } else if (sources && typeof sources === 'object' && sources[category]) {
      var cat = sources[category];
      var catItems = Array.isArray(cat.items) ? cat.items : [];
      catItems.forEach(function (it) {
        if (it && it.key === item && it.properties && Array.isArray(it.properties[property])) {
          out = out.concat(it.properties[property]);
        }
      });
    }
  });
  return out;
}

function instanceAt(list, wanted) {
  if (!Array.isArray(list) || !list.length) return null;
  var idx = parseInt(wanted, 10);
  if (isNaN(idx) || idx < 0) idx = 0;
  return list[idx < list.length ? idx : list.length - 1];
}

function findSiblingBitmap(props) {
  if (!props || typeof props !== 'object') return null;
  var preferred = ['image', 'icon', 'condition', 'artwork', 'app_icon', 'weather_icon'];
  var i, k, p, bmp;
  for (i = 0; i < preferred.length; i++) {
    k = preferred[i];
    p = props[k];
    bmp = p && (p.image || p.icon);
    if (bmp && bmp.pixels && bmp.palette) return bmp;
  }
  var keys = Object.keys(props);
  for (i = 0; i < keys.length; i++) {
    p = props[keys[i]];
    bmp = p && (p.image || p.icon);
    if (bmp && bmp.pixels && bmp.palette) return bmp;
  }
  return null;
}

// Extract the best watch-friendly value, optional 0..100 fill percent, and
// optional 4-bpp palettized bitmap from a Pebble Manifest v2 plugin instance.
// style: 0=Auto (Smart), 1=Icon / Image, 2=Text / Value
function extractPluginShape(instance, preferredProp, style) {
  if (!instance || !instance.properties) return null;
  var st = (style === 1 || style === 2) ? style : 0;
  var props = instance.properties;
  var propObj = (preferredProp && props[preferredProp]) || null;
  var propKey = preferredProp || '';

  if (!propObj) {
    var keys = Object.keys(props);
    if (!keys.length) return null;
    propKey = keys.filter(function (k) { return k !== 'name'; })[0] || keys[0];
    propObj = props[propKey];
  }
  if (!propObj || typeof propObj !== 'object') return null;

  var label = shortLabelFromKey(propKey);
  var text = '';
  var pct = -1;

  if (propObj.numericValue && propObj.numericValue.value != null) {
    var nv = propObj.numericValue;
    var num = Number(nv.value);
    var unit = String(nv.unit || '');
    if (unit === '%' && !isNaN(num)) {
      pct = Math.max(0, Math.min(100, Math.round(num)));
    } else if (nv.min != null && nv.max != null && nv.max > nv.min && !isNaN(num)) {
      pct = Math.max(0, Math.min(100, Math.round(((num - nv.min) / (nv.max - nv.min)) * 100)));
    }
    var shortNum = propObj.shortText && propObj.shortText.text;
    text = shortNum ? String(shortNum) : (Math.round(num) + unit);
  } else if (propObj.boolean && propObj.boolean.value != null) {
    text = propObj.boolean.value ? 'ON' : 'OFF';
    pct = propObj.boolean.value ? 100 : 0;
  } else if (propObj.timestamp && propObj.timestamp.value != null) {
    text = formatTimestamp(propObj.timestamp.value);
  } else if (propObj.shortText && propObj.shortText.text != null) {
    text = String(propObj.shortText.text);
  } else if (propObj.longText && propObj.longText.text != null) {
    text = String(propObj.longText.text);
  }

  var fallbackText = String(text || '').slice(0, 24);

  var bitmap = propObj.image || propObj.icon || null;
  if (!(bitmap && bitmap.pixels && bitmap.palette)) bitmap = null;
  if (st === 1 && !bitmap) {
    bitmap = findSiblingBitmap(props);
  }

  var useBitmap = !!(bitmap && (st === 1 || (st === 0 && !propObj.numericValue)));
  if (useBitmap) {
    return {
      isImage: true,
      label: label,
      value: fallbackText || '—',
      pct: -1,
      bitmap: {
        width: bitmap.width,
        height: bitmap.height,
        palette: bitmap.palette,
        pixels: bitmap.pixels
      }
    };
  }

  if (!fallbackText) return null;
  return {
    isImage: false,
    label: label,
    value: fallbackText,
    pct: pct
  };
}

function listInstalledPlugins() {
  try {
    if (typeof Pebble !== 'undefined' && typeof Pebble.enumeratePlugins === 'function') {
      var list = Pebble.enumeratePlugins();
      return Array.isArray(list) ? list : [];
    }
  } catch (e) {
    console.log('enumeratePlugins failed: ' + e);
  }
  return [];
}

function buildPluginOptions(plugins) {
  var opts = [];
  (plugins || []).forEach(function (pl) {
    if (!pl) return;
    var pname = pl.name || pl.displayName || 'Plugin';
    var sources = pl.sources;

    if (Array.isArray(sources)) {
      sources.forEach(function (src) {
        if (!src || !src.category) return;
        var items = Array.isArray(src.items) ? src.items : [];
        var propMap = (src.properties && typeof src.properties === 'object') ? src.properties : {};
        var propKeys = Object.keys(propMap).filter(function (pk) {
          return pk !== 'name' && hasDrawableShape(propMap[pk]);
        });
        items.forEach(function (itemKey) {
          var itemStr = (typeof itemKey === 'string') ? itemKey : (itemKey && itemKey.key) || '';
          if (!itemStr) return;
          if (!propKeys.length) {
            opts.push({
              pluginName: pname,
              category: src.category,
              item: itemStr,
              property: '',
              shapes: [],
              hasIcon: false,
              hasNumeric: false,
              name: formatPropName(itemStr),
              label: shortLabelFromKey(itemStr)
            });
            return;
          }
          propKeys.forEach(function (pk) {
            var shapes = Array.isArray(propMap[pk]) ? propMap[pk] : [];
            opts.push({
              pluginName: pname,
              category: src.category,
              item: itemStr,
              property: pk,
              shapes: shapes,
              hasIcon: shapes.indexOf('icon') !== -1 || shapes.indexOf('image') !== -1,
              hasNumeric: shapes.indexOf('numericValue') !== -1,
              name: formatPropName(pk),
              label: shortLabelFromKey(pk)
            });
          });
        });
      });
    } else if (sources && typeof sources === 'object') {
      Object.keys(sources).forEach(function (cat) {
        var items = (sources[cat] && sources[cat].items) || [];
        items.forEach(function (it) {
          var key = (typeof it === 'string') ? it : (it && it.key) || '';
          if (!key) return;
          var label = (it && it.name) || formatPropName(key);
          opts.push({
            pluginName: pname,
            category: cat,
            item: key,
            property: '',
            shapes: [],
            hasIcon: false,
            hasNumeric: false,
            name: label,
            label: shortLabelFromKey(key)
          });
        });
      });
    }
  });
  return opts;
}

function flushMessageQueue() {
  if (msgSending || !msgQueue.length) return;
  if (typeof Pebble === 'undefined' || !Pebble.sendAppMessage) {
    msgQueue = [];
    return;
  }
  msgSending = true;
  var item = msgQueue.shift();
  Pebble.sendAppMessage(item.dict, function () {
    msgSending = false;
    if (item.onDone) item.onDone();
    flushMessageQueue();
  }, function (e) {
    msgSending = false;
    if (!item.retried) {
      item.retried = true;
      msgQueue.unshift(item);
      setTimeout(flushMessageQueue, 120);
      return;
    }
    console.log('sendAppMessage failed: ' + JSON.stringify(e));
    if (item.onFail) item.onFail(e);
    flushMessageQueue();
  });
}

function enqueueMessage(dict, onDone, onFail) {
  if (typeof Pebble === 'undefined' || !Pebble.sendAppMessage || !dict) return;
  msgQueue.push({ dict: dict, onDone: onDone, onFail: onFail, retried: false });
  flushMessageQueue();
}

function sendConfigToWatch(cfg) {
  var dict = {
    THEME: cfg.theme,
    LAYOUT: cfg.layout,
    TILE_BG: cfg.tileBg,
    CLOCK_COLOR: cfg.clockColor,
    COLON_COLOR: cfg.colonColor,
    DATE_COLOR: cfg.dateColor,
    DATE_FMT: cfg.dateFmt,
    FLICK_MODE: cfg.flickMode,
    PAGE_TRIGGER: cfg.pageTrigger,
    TRIGGER_SENS: cfg.triggerSens
  };
  for (var i = 0; i < SLOT_COUNT; i++) {
    dict['SLOT' + i + '_MODE'] = cfg.slots[i].mode;
    dict['SLOT' + i + '_STYLE'] = cfg.slots[i].style;
  }
  enqueueMessage(dict);
}

function sendSlotToWatch(idx, data) {
  if (!data || idx < 0 || idx >= SLOT_COUNT) return;
  if (data.isImage && data.bitmap) {
    if (sentPixels[idx] === data.bitmap.pixels) return;
    sentPixels[idx] = data.bitmap.pixels;
    enqueueMessage({
      IMG_SLOT: idx,
      IMG_WIDTH: data.bitmap.width,
      IMG_HEIGHT: data.bitmap.height,
      IMG_PALETTE: bytesOf(data.bitmap.palette),
      IMG_PIXELS: bytesOf(data.bitmap.pixels),
      IMG_LABEL: String(data.label || 'PLG').slice(0, 11),
      IMG_FALLBACK: String(data.value || '—').slice(0, 27),
      IMG_EXPIRES: data.expiresAt || 0
    }, null, function () {
      sentPixels[idx] = '';
    });
    return;
  }

  sentPixels[idx] = '';
  enqueueMessage({
    SLOT_IDX: idx,
    SLOT_LABEL: String(data.label || 'PLG').slice(0, 11),
    SLOT_VALUE: String(data.value || '—').slice(0, 27),
    SLOT_PCT: (data.pct != null && data.pct >= 0) ? Math.min(100, Math.round(data.pct)) : -1,
    SLOT_EXPIRES: data.expiresAt || 0,
    SLOT_ICON: data.iconId || 0
  });
}

function clearSubscriptions() {
  activeSubs.forEach(function (sub) {
    try { if (sub && typeof sub.unsubscribe === 'function') sub.unsubscribe(); } catch (e) {}
  });
  activeSubs = [];
}

function subscribeSlotSource(idx, category, item, property, customLabel, instanceIdx, style) {
  if (typeof Pebble === 'undefined' || typeof Pebble.subscribeToSource !== 'function') return;
  if (!category || !item) return;

  var st = (style === 1 || style === 2) ? style : 0;
  var plugins = listInstalledPlugins();
  var shapes = property ? declaredShapes(plugins, category, item, property) : [];
  var wantsIcon = (st === 1) ||
    (st === 0 && (!shapes.length || shapes.indexOf('icon') !== -1 || shapes.indexOf('image') !== -1));

  var req = {
    category: category,
    item: item,
    onData: function (env) {
      var inst = instanceAt(env && env.instances, instanceIdx);
      var shaped = extractPluginShape(inst, property, st);
      if (!shaped) return;
      if (customLabel) shaped.label = customLabel;
      var propObj = (inst && inst.properties && property) ? inst.properties[property] : null;
      shaped.iconId = inferSlotIcon(category, item, property, inst, shaped.value, shaped.pct, propObj);
      shaped.expiresAt = (env && env.validUntilMs) ? Math.floor(env.validUntilMs / 1000) : 0;
      sendSlotToWatch(idx, shaped);
    },
    onError: function (err) {
      console.log('slot ' + idx + ' sub error: ' + JSON.stringify(err));
    }
  };
  if (property && st !== 1) {
    var reqProps = ['name', property];
    if (category === 'weather' && reqProps.indexOf('condition') === -1) {
      reqProps.push('condition');
    }
    if ((/batt/.test(property) || category === 'phone')) {
      if (declaredShapes(plugins, category, item, 'charging').length) reqProps.push('charging');
      if (declaredShapes(plugins, category, item, 'is_charging').length) reqProps.push('is_charging');
    }
    if (category === 'music' && declaredShapes(plugins, category, item, 'playing').length) {
      reqProps.push('playing');
    }
    req.properties = reqProps;
  }
  if (wantsIcon) {
    req.iconPixelSize = { w: iconSize, h: iconSize };
  }

  var sub = Pebble.subscribeToSource(req);
  if (sub) activeSubs.push(sub);
}

function startSubscriptions() {
  clearSubscriptions();
  sentPixels = ['', '', '', '', '', ''];
  if (typeof Pebble === 'undefined' || typeof Pebble.subscribeToSource !== 'function') return;
  var cfg = getConfig();
  var activeCount = (cfg.pageTrigger === 4) ? SLOTS_PER_PAGE : SLOT_COUNT;
  var needsAutoPrefs = false;

  for (var idx = 0; idx < activeCount; idx++) {
    var slot = cfg.slots[idx];
    if (slot.mode !== 0) continue;
    if (slot.category && slot.item) {
      subscribeSlotSource(idx, slot.category, slot.item, slot.property, slot.label, slot.index, slot.style);
    } else {
      needsAutoPrefs = true;
    }
  }

  if (needsAutoPrefs) {
    var prefSub = Pebble.subscribeToSource({
      category: 'preferences',
      item: 'complications',
      onData: function (env) {
        var instances = (env && env.instances) || [];
        for (var i = 0; i < activeCount; i++) {
          var s = cfg.slots[i];
          if (s.mode !== 0 || (s.category && s.item)) continue;
          var pref = instances[i];
          if (!pref || !pref.properties) continue;
          var cat = pref.properties.category && pref.properties.category.shortText && pref.properties.category.shortText.text;
          var item = pref.properties.item && pref.properties.item.shortText && pref.properties.item.shortText.text;
          var prop = pref.properties.property && pref.properties.property.shortText && pref.properties.property.shortText.text;
          var instIdx = (pref.properties.index && pref.properties.index.numericValue && pref.properties.index.numericValue.value != null)
            ? pref.properties.index.numericValue.value : 0;
          if (cat && item) {
            subscribeSlotSource(i, cat, item, prop || '', s.label, instIdx, s.style);
          }
        }
      },
      onError: function (err) {
        console.log('preferences/complications unavailable: ' + JSON.stringify(err));
      }
    });
    if (prefSub) activeSubs.push(prefSub);
  }
}

function escapeHtml(s) {
  return String(s || '')
    .replace(/&/g, '&amp;').replace(/</g, '&lt;')
    .replace(/>/g, '&gt;').replace(/"/g, '&quot;');
}

function safeJsonForScript(obj) {
  return JSON.stringify(obj).replace(/</g, '\\u003c').replace(/>/g, '\\u003e');
}

function buildConfigHtml(cfg, plugins) {
  var pluginOpts = buildPluginOptions(plugins).map(function (p) {
    return {
      v: 'plugin:' + p.category + '|' + p.item + '|' + (p.property || '') + '|' + (p.label || ''),
      t: p.pluginName + ' · ' + p.name + shapeBadgeText(p.shapes)
    };
  });

  var curSlotVals = [];
  var curSlotStyles = [];
  for (var i = 0; i < SLOT_COUNT; i++) {
    var cur = cfg.slots[i];
    curSlotVals.push(
      (cur.mode === 0 && cur.category && cur.item)
        ? ('plugin:' + cur.category + '|' + cur.item + '|' + (cur.property || '') + '|' + (cur.label || ''))
        : ('mode:' + cur.mode)
    );
    curSlotStyles.push(cur.style || 0);
  }

  function slotCard(idx, title) {
    return '<div class="card">' +
      '<div class="card-title">' + escapeHtml(title) + '</div>' +
      '<label class="inner">Source</label>' +
      '<select id="slot' + idx + '"></select>' +
      '<label class="inner">Display Style</label>' +
      '<select id="style' + idx + '"></select>' +
      '</div>';
  }

  return '<!doctype html><html><head><meta name="viewport" content="width=device-width,initial-scale=1">' +
    '<style>' +
    'body{font-family:-apple-system,Segoe UI,Roboto,sans-serif;margin:0;background:#07080b;color:#f0f3f9}' +
    '.wrap{max-width:480px;margin:0 auto;padding:24px 20px 36px}' +
    'h1{font-size:22px;font-weight:800;margin:0 0 4px}' +
    '.sub{color:#8c99ad;font-size:13px;margin:0 0 18px}' +
    '.sec{font-size:12px;font-weight:800;text-transform:uppercase;letter-spacing:.1em;color:#f0f3f9;margin:20px 0 8px}' +
    '.card{background:#0e121b;border:1px solid #1e2536;border-radius:14px;padding:10px 14px 12px;margin-bottom:10px}' +
    '.card-title{font-size:11px;font-weight:800;text-transform:uppercase;letter-spacing:.08em;color:#38bdf8;margin-bottom:2px}' +
    'label{display:block;font-size:11px;font-weight:700;text-transform:uppercase;letter-spacing:.08em;color:#8c99ad;margin:16px 0 6px}' +
    'label.inner{margin:8px 0 4px}' +
    'select{width:100%;padding:10px;border-radius:10px;border:1px solid #262e42;background:#121620;color:#fff;font-size:14px}' +
    '.note{font-size:12px;color:#6c768d;margin:8px 0 4px;line-height:1.4}' +
    '.sw-row{display:flex;flex-wrap:wrap;gap:8px;align-items:center;margin:4px 0 2px}' +
    '.sw{width:30px;height:30px;border-radius:50%;border:2px solid #2b344a;padding:0;background:#182032;color:#dce3ef;font-size:10px;font-weight:800;cursor:pointer;box-sizing:border-box}' +
    '.sw.auto{width:auto;padding:0 10px;border-radius:15px}' +
    '.sw.sel{border-color:#fff;box-shadow:0 0 0 2px #38bdf8}' +
    '.sw-val{color:#cbd5e1;font-weight:600;text-transform:none;letter-spacing:0}' +
    '.save{margin-top:24px;width:100%;padding:14px;border:none;border-radius:13px;background:#38bdf8;color:#03121a;font-size:16px;font-weight:800;cursor:pointer}' +
    '</style></head><body><div class="wrap">' +
    '<h1>Modular Bento</h1>' +
    '<p class="sub">Extra-tall Antonio + Manifest v2 Plugin Complications</p>' +
    '<label>Page Switching Trigger</label>' +
    '<select id="pagetrigger">' +
      '<option value="0"' + (cfg.pageTrigger === 0 ? ' selected' : '') + '>Soft Finger Tap on Watch (Default)</option>' +
      '<option value="1"' + (cfg.pageTrigger === 1 ? ' selected' : '') + '>Gentle Wrist Tilt (No Snapping)</option>' +
      '<option value="2"' + (cfg.pageTrigger === 2 ? ' selected' : '') + '>Auto-Cycle Every Minute (Zero Motion)</option>' +
      '<option value="3"' + (cfg.pageTrigger === 3 ? ' selected' : '') + '>Hardware Flick (Pebble Native)</option>' +
      '<option value="4"' + (cfg.pageTrigger === 4 ? ' selected' : '') + '>Off (Single Page)</option>' +
    '</select>' +
    '<div id="senswrap">' +
      '<label>Trigger Sensitivity</label>' +
      '<select id="triggersens">' +
        '<option value="0"' + (cfg.triggerSens === 0 ? ' selected' : '') + '>Light</option>' +
        '<option value="1"' + (cfg.triggerSens === 1 ? ' selected' : '') + '>Medium (Default)</option>' +
        '<option value="2"' + (cfg.triggerSens === 2 ? ' selected' : '') + '>Firm</option>' +
      '</select>' +
    '</div>' +
    '<div id="behavwrap">' +
      '<label>After Switching Pages</label>' +
      '<select id="flickmode">' +
        '<option value="0"' + (cfg.flickMode === 0 ? ' selected' : '') + '>Auto-return to Page 1 after 10s (Default)</option>' +
        '<option value="1"' + (cfg.flickMode === 1 ? ' selected' : '') + '>Stay on page until next trigger</option>' +
      '</select>' +
    '</div>' +
    '<div class="sec">Page 1 (Default)</div>' +
    slotCard(0, 'Left Slot') +
    slotCard(1, 'Center Slot') +
    slotCard(2, 'Right Slot') +
    '<div class="sec" id="p2head">Page 2 (Extra Complications)</div>' +
    '<div id="p2wrap">' +
    slotCard(3, 'Left Slot') +
    slotCard(4, 'Center Slot') +
    slotCard(5, 'Right Slot') +
    '</div>' +
    '<p class="note">' + pluginOpts.length + ' plugin source' + (pluginOpts.length === 1 ? '' : 's') +
    ' discovered on your phone. Auto mode falls back to Watch Battery, Steps, Week #, HR, and BT when offline.</p>' +
    '<label>Bottom Layout</label>' +
    '<select id="layout">' +
      '<option value="0"' + (cfg.layout === 0 ? ' selected' : '') + '>Bento Pill Tiles (Default)</option>' +
      '<option value="1"' + (cfg.layout === 1 ? ' selected' : '') + '>Circular Gauges</option>' +
      '<option value="2"' + (cfg.layout === 2 ? ' selected' : '') + '>Swiss Hairline Columns</option>' +
    '</select>' +
    '<div id="tilebgwrap">' +
      '<label>Tile Background</label>' +
      '<select id="tilebg">' +
        '<option value="0"' + (cfg.tileBg === 0 ? ' selected' : '') + '>Outline Only (Default)</option>' +
        '<option value="1"' + (cfg.tileBg === 1 ? ' selected' : '') + '>Borderless Clean</option>' +
        '<option value="2"' + (cfg.tileBg === 2 ? ' selected' : '') + '>Filled Card</option>' +
      '</select>' +
    '</div>' +
    '<label>Color Theme</label>' +
    '<select id="theme">' +
      '<option value="0"' + (cfg.theme === 0 ? ' selected' : '') + '>Obsidian Blue (Default)</option>' +
      '<option value="1"' + (cfg.theme === 1 ? ' selected' : '') + '>Ultra Orange</option>' +
      '<option value="2"' + (cfg.theme === 2 ? ' selected' : '') + '>Tesla Crimson</option>' +
      '<option value="3"' + (cfg.theme === 3 ? ' selected' : '') + '>Daylight Paper</option>' +
    '</select>' +
    '<label>Clock Color · <span class="sw-val" id="clockcolor_lbl">Auto</span></label>' +
    '<input type="hidden" id="clockcolor" value="' + cfg.clockColor + '">' +
    '<div class="sw-row" id="clockcolor_sw"></div>' +
    '<label>Colon Color · <span class="sw-val" id="coloncolor_lbl">Auto</span></label>' +
    '<input type="hidden" id="coloncolor" value="' + cfg.colonColor + '">' +
    '<div class="sw-row" id="coloncolor_sw"></div>' +
    '<label>Date Color · <span class="sw-val" id="datecolor_lbl">Auto</span></label>' +
    '<input type="hidden" id="datecolor" value="' + cfg.dateColor + '">' +
    '<div class="sw-row" id="datecolor_sw"></div>' +
    '<label>Date Format</label>' +
    '<select id="datefmt">' +
      '<option value="0"' + (cfg.dateFmt === 0 ? ' selected' : '') + '>TUE · DEC 30</option>' +
      '<option value="1"' + (cfg.dateFmt === 1 ? ' selected' : '') + '>DEC 30</option>' +
      '<option value="2"' + (cfg.dateFmt === 2 ? ' selected' : '') + '>30 DEC</option>' +
    '</select>' +
    '<button type="button" class="save" onclick="save()">Save &amp; Sync</button>' +
    '</div><script>' +
    'var PLUGINS=' + safeJsonForScript(pluginOpts) + ';' +
    'var BUILTINS=' + safeJsonForScript(BUILTIN_LABELS) + ';' +
    'var STYLES=' + safeJsonForScript(STYLE_LABELS) + ';' +
    'var COLORS=' + safeJsonForScript(COLOR_OPTIONS) + ';' +
    'var CUR_VALS=' + safeJsonForScript(curSlotVals) + ';' +
    'var CUR_STYLES=' + safeJsonForScript(curSlotStyles) + ';' +
    'function buildSwatches(id){var inp=document.getElementById(id);var row=document.getElementById(id+"_sw");var lbl=document.getElementById(id+"_lbl");var cur=parseInt(inp.value,10)||0;' +
    'function sync(){var btns=row.querySelectorAll("button");for(var j=0;j<btns.length;j++){var bv=parseInt(btns[j].getAttribute("data-v"),10);btns[j].className="sw"+(bv===0?" auto":"")+(bv===cur?" sel":"");if(bv===cur)lbl.textContent=COLORS[j].n;}}' +
    'COLORS.forEach(function(c){var b=document.createElement("button");b.type="button";b.setAttribute("data-v",String(c.v));b.title=c.n;if(c.v===0){b.textContent="Auto";}else{b.style.background=c.h;}b.addEventListener("click",function(){cur=c.v;inp.value=String(c.v);sync();});row.appendChild(b);});sync();}' +
    'function addOpt(sel,val,txt,isSel){var o=document.createElement("option");o.value=val;o.textContent=txt;if(isSel)o.selected=true;sel.appendChild(o);}' +
    'function populate(){for(var i=0;i<' + SLOT_COUNT + ';i++){var sel=document.getElementById("slot"+i);var cur=CUR_VALS[i];' +
    'Object.keys(BUILTINS).forEach(function(k){var v="mode:"+k;var txt=(k==="0")?("Auto (Pebble Complication #"+(i+1)+")"):BUILTINS[k];addOpt(sel,v,txt,cur===v);});' +
    'PLUGINS.forEach(function(p){addOpt(sel,p.v,p.t,cur===p.v);});' +
    'var st=document.getElementById("style"+i);Object.keys(STYLES).forEach(function(sk){var sn=parseInt(sk,10);addOpt(st,String(sn),STYLES[sk],CUR_STYLES[i]===sn);});}}' +
    'function syncTriggerUi(){var t=parseInt(document.getElementById("pagetrigger").value,10);var off=t===4;var usesSens=t===0||t===1;var usesBehav=t===0||t===1||t===3;document.getElementById("senswrap").style.display=usesSens?"block":"none";document.getElementById("behavwrap").style.display=usesBehav?"block":"none";document.getElementById("p2head").style.display=off?"none":"block";document.getElementById("p2wrap").style.display=off?"none":"block";}' +
    'function syncLayoutUi(){var isBento=document.getElementById("layout").value==="0";document.getElementById("tilebgwrap").style.display=isBento?"block":"none";}' +
    'document.getElementById("pagetrigger").addEventListener("change",syncTriggerUi);document.getElementById("layout").addEventListener("change",syncLayoutUi);populate();buildSwatches("clockcolor");buildSwatches("coloncolor");buildSwatches("datecolor");syncTriggerUi();syncLayoutUi();' +
    'function parseSlot(idx){var v=document.getElementById("slot"+idx).value;var st=parseInt(document.getElementById("style"+idx).value,10)||0;if(v.indexOf("plugin:")===0){var p=v.slice(7).split("|");return {mode:0,style:st,category:p[0],item:p[1],property:p[2]||"",index:0,label:p[3]||""};}return {mode:parseInt(v.slice(5),10)||0,style:st,category:"",item:"",property:"",index:0,label:""};}' +
    'function save(){var slots=[];for(var i=0;i<' + SLOT_COUNT + ';i++)slots.push(parseSlot(i));var out={theme:parseInt(document.getElementById("theme").value,10)||0,layout:parseInt(document.getElementById("layout").value,10)||0,tileBg:parseInt(document.getElementById("tilebg").value,10)||0,clockColor:parseInt(document.getElementById("clockcolor").value,10)||0,colonColor:parseInt(document.getElementById("coloncolor").value,10)||0,dateColor:parseInt(document.getElementById("datecolor").value,10)||0,dateFmt:parseInt(document.getElementById("datefmt").value,10)||0,flickMode:parseInt(document.getElementById("flickmode").value,10)||0,pageTrigger:parseInt(document.getElementById("pagetrigger").value,10)||0,triggerSens:parseInt(document.getElementById("triggersens").value,10)||0,slots:slots};var rt=(location.href.match(/[?&]return_to=([^&#]*)/)||[])[1];var base=rt?decodeURIComponent(rt):"pebblejs://close#";location.href=base+encodeURIComponent(JSON.stringify(out));}' +
    '</scr' + 'ipt></body></html>';
}

if (typeof Pebble !== 'undefined' && Pebble.addEventListener) {
  Pebble.addEventListener('ready', function () {
    enqueueMessage({ HELLO: 1 });
    sendConfigToWatch(getConfig());
    startSubscriptions();
  });

  Pebble.addEventListener('appmessage', function (e) {
    var sz = e && e.payload && e.payload.ICON_SIZE;
    if (typeof sz === 'number' && sz > 0 && sz !== iconSize) {
      iconSize = sz;
      sentPixels = ['', '', '', '', '', ''];
      startSubscriptions();
    }
  });

  Pebble.addEventListener('showConfiguration', function () {
    var html = buildConfigHtml(getConfig(), listInstalledPlugins());
    Pebble.openURL('data:text/html,' + encodeURIComponent(html));
  });

  Pebble.addEventListener('webviewclosed', function (e) {
    if (!e || !e.response) return;
    var parsed;
    try { parsed = JSON.parse(decodeURIComponent(e.response)); }
    catch (err) { try { parsed = JSON.parse(e.response); } catch (e2) { return; } }
    saveConfig(parsed);
    var cfg = getConfig();
    sendConfigToWatch(cfg);
    startSubscriptions();
  });
}

if (typeof module !== 'undefined' && module.exports) {
  module.exports = {
    SLOT_COUNT: SLOT_COUNT,
    ICONS: ICONS,
    inferSlotIcon: inferSlotIcon,
    getConfig: getConfig,
    saveConfig: saveConfig,
    bytesOf: bytesOf,
    shortLabelFromKey: shortLabelFromKey,
    declaredShapes: declaredShapes,
    extractPluginShape: extractPluginShape,
    buildPluginOptions: buildPluginOptions,
    buildConfigHtml: buildConfigHtml,
    startSubscriptions: startSubscriptions
  };
}
