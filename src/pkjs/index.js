// PebbleKit JS for Modular Bento (Manifest v2 Plugins & Complications).
// Discovers installed Pebble plugins via Pebble.enumeratePlugins(), supports
// both automatic binding via preferences/complications and explicit per-slot
// plugin subscriptions, and falls back gracefully to built-in watch sources.

var DEFAULT_CONFIG = {
  theme: 0,     // 0=Obsidian Blue, 1=Ultra Orange, 2=Tesla Crimson, 3=Daylight Paper
  layout: 0,    // 0=Bento Pill Tiles, 1=Circular Gauges, 2=Swiss Hairline
  dateFmt: 0,   // 0=TUE · DEC 30, 1=DEC 30, 2=30 DEC
  slots: [
    { mode: 0, category: '', item: '', property: '', label: '' },
    { mode: 0, category: '', item: '', property: '', label: '' },
    { mode: 0, category: '', item: '', property: '', label: '' }
  ]
};

var BUILTIN_LABELS = {
  0: 'Auto (Plugin)',
  1: 'Watch Battery',
  2: 'Steps (Health)',
  3: 'Heart Rate',
  4: 'Week Number',
  5: 'Bluetooth'
};

var activeSubs = [];

function getConfig() {
  try {
    var raw = JSON.parse(localStorage.getItem('modular_cfg') || 'null');
    if (!raw || typeof raw !== 'object') return JSON.parse(JSON.stringify(DEFAULT_CONFIG));
    var slots = [0, 1, 2].map(function (i) {
      var s = (Array.isArray(raw.slots) && raw.slots[i]) || {};
      return {
        mode: Math.max(0, Math.min(5, parseInt(s.mode, 10) || 0)),
        category: String(s.category || ''),
        item: String(s.item || ''),
        property: String(s.property || ''),
        label: String(s.label || '').slice(0, 6).toUpperCase()
      };
    });
    return {
      theme: Math.max(0, Math.min(3, parseInt(raw.theme, 10) || 0)),
      layout: Math.max(0, Math.min(2, parseInt(raw.layout, 10) || 0)),
      dateFmt: Math.max(0, Math.min(2, parseInt(raw.dateFmt, 10) || 0)),
      slots: slots
    };
  } catch (e) {
    return JSON.parse(JSON.stringify(DEFAULT_CONFIG));
  }
}

function saveConfig(cfg) {
  localStorage.setItem('modular_cfg', JSON.stringify(cfg));
}

function shortLabelFromKey(key) {
  var k = String(key || '').toLowerCase();
  if (/batt|charge/.test(k)) return 'BAT';
  if (/temp|weather|cond/.test(k)) return 'WX';
  if (/range|mile/.test(k)) return 'RNG';
  if (/step/.test(k)) return 'STP';
  if (/heart|bpm|hr/.test(k)) return 'BPM';
  if (/lock/.test(k)) return 'LCK';
  if (/clim|ac/.test(k)) return 'AC';
  if (/cal|event/.test(k)) return 'CAL';
  if (/uv/.test(k)) return 'UV';
  if (/phone/.test(k)) return 'PHN';
  return k.replace(/[^a-z0-9]/g, '').slice(0, 3).toUpperCase() || 'PLG';
}

// Extract the best watch-friendly value & optional 0..100 fill percent from a
// Pebble Manifest v2 plugin instance property map.
function extractPluginShape(instance, preferredProp) {
  if (!instance || !instance.properties) return null;
  var props = instance.properties;
  var propObj = (preferredProp && props[preferredProp]) || null;
  var propKey = preferredProp || '';

  if (!propObj) {
    var keys = Object.keys(props);
    if (!keys.length) return null;
    propKey = keys[0];
    propObj = props[propKey];
  }
  if (!propObj || typeof propObj !== 'object') return null;

  if (propObj.numericValue && propObj.numericValue.value != null) {
    var nv = propObj.numericValue;
    var num = Number(nv.value);
    var unit = String(nv.unit || '');
    var pct = -1;
    if (unit === '%' && !isNaN(num)) {
      pct = Math.max(0, Math.min(100, Math.round(num)));
    } else if (nv.min != null && nv.max != null && nv.max > nv.min && !isNaN(num)) {
      pct = Math.max(0, Math.min(100, Math.round(((num - nv.min) / (nv.max - nv.min)) * 100)));
    }
    var shortStr = propObj.shortText && propObj.shortText.text;
    var text = shortStr ? String(shortStr) : (Math.round(num) + unit);
    return { label: shortLabelFromKey(propKey), value: text.slice(0, 8), pct: pct };
  }

  if (propObj.shortText && propObj.shortText.text != null) {
    return {
      label: shortLabelFromKey(propKey),
      value: String(propObj.shortText.text).slice(0, 8),
      pct: -1
    };
  }

  if (propObj.longText && propObj.longText.text != null) {
    return {
      label: shortLabelFromKey(propKey),
      value: String(propObj.longText.text).slice(0, 6),
      pct: -1
    };
  }

  return null;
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
    var pname = pl.displayName || pl.name || 'Plugin';
    var sources = pl.sources || {};
    Object.keys(sources).forEach(function (cat) {
      var items = (sources[cat] && sources[cat].items) || [];
      items.forEach(function (it) {
        opts.push({
          pluginName: pname,
          category: cat,
          item: it.key || '',
          name: it.name || it.key || cat,
          label: shortLabelFromKey(it.key || cat)
        });
      });
    });
  });
  return opts;
}

function sendConfigToWatch(cfg) {
  if (typeof Pebble === 'undefined' || !Pebble.sendAppMessage) return;
  Pebble.sendAppMessage({
    THEME: cfg.theme,
    LAYOUT: cfg.layout,
    DATE_FMT: cfg.dateFmt,
    SLOT0_MODE: cfg.slots[0].mode,
    SLOT1_MODE: cfg.slots[1].mode,
    SLOT2_MODE: cfg.slots[2].mode
  }, function () {}, function (e) {
    console.log('sendConfig failed: ' + JSON.stringify(e));
  });
}

function sendSlotToWatch(idx, data) {
  if (typeof Pebble === 'undefined' || !Pebble.sendAppMessage || !data) return;
  var dict = {};
  dict['SLOT' + idx + '_LABEL'] = String(data.label || 'PLG').slice(0, 7);
  dict['SLOT' + idx + '_VALUE'] = String(data.value || '—').slice(0, 11);
  dict['SLOT' + idx + '_PCT'] = (data.pct != null && data.pct >= 0) ? Math.min(100, Math.round(data.pct)) : -1;
  dict['SLOT' + idx + '_EXPIRES'] = data.expiresAt || 0;
  Pebble.sendAppMessage(dict, function () {}, function (e) {
    console.log('sendSlot ' + idx + ' failed: ' + JSON.stringify(e));
  });
}

function clearSubscriptions() {
  activeSubs.forEach(function (sub) {
    try { if (sub && typeof sub.unsubscribe === 'function') sub.unsubscribe(); } catch (e) {}
  });
  activeSubs = [];
}

function subscribeSlotSource(idx, category, item, property, customLabel) {
  if (typeof Pebble === 'undefined' || typeof Pebble.subscribeToSource !== 'function') return;
  if (!category || !item) return;
  var sub = Pebble.subscribeToSource({
    category: category,
    item: item,
    onData: function (env) {
      var inst = env && env.instances && env.instances[0];
      var shaped = extractPluginShape(inst, property);
      if (!shaped) return;
      if (customLabel) shaped.label = customLabel;
      shaped.expiresAt = (env && env.validUntilMs) ? Math.floor(env.validUntilMs / 1000) : 0;
      sendSlotToWatch(idx, shaped);
    },
    onError: function (err) {
      console.log('slot ' + idx + ' sub error: ' + JSON.stringify(err));
    }
  });
  if (sub) activeSubs.push(sub);
}

function startSubscriptions() {
  clearSubscriptions();
  if (typeof Pebble === 'undefined' || typeof Pebble.subscribeToSource !== 'function') return;
  var cfg = getConfig();
  var needsAutoPrefs = false;

  cfg.slots.forEach(function (slot, idx) {
    if (slot.mode !== 0) return;
    if (slot.category && slot.item) {
      subscribeSlotSource(idx, slot.category, slot.item, slot.property, slot.label);
    } else {
      needsAutoPrefs = true;
    }
  });

  if (needsAutoPrefs) {
    var prefSub = Pebble.subscribeToSource({
      category: 'preferences',
      item: 'complications',
      onData: function (env) {
        var instances = (env && env.instances) || [];
        cfg.slots.forEach(function (slot, idx) {
          if (slot.mode !== 0 || (slot.category && slot.item)) return;
          var pref = instances[idx];
          if (!pref || !pref.properties) return;
          var cat = pref.properties.category && pref.properties.category.shortText && pref.properties.category.shortText.text;
          var item = pref.properties.item && pref.properties.item.shortText && pref.properties.item.shortText.text;
          var prop = pref.properties.property && pref.properties.property.shortText && pref.properties.property.shortText.text;
          if (cat && item) subscribeSlotSource(idx, cat, item, prop || '', slot.label);
        });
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

function buildConfigHtml(cfg, plugins) {
  var pluginOpts = buildPluginOptions(plugins);
  function slotSelect(idx) {
    var cur = cfg.slots[idx];
    var curVal = (cur.mode === 0 && cur.category && cur.item)
      ? ('plugin:' + cur.category + '|' + cur.item + '|' + cur.label)
      : ('mode:' + cur.mode);
    var html = '<select id="slot' + idx + '">';
    Object.keys(BUILTIN_LABELS).forEach(function (k) {
      var v = 'mode:' + k;
      html += '<option value="' + v + '"' + (curVal === v ? ' selected' : '') + '>' + BUILTIN_LABELS[k] + '</option>';
    });
    pluginOpts.forEach(function (p) {
      var v = 'plugin:' + p.category + '|' + p.item + '|' + p.label;
      html += '<option value="' + escapeHtml(v) + '"' + (curVal === v ? ' selected' : '') + '>' +
              escapeHtml(p.pluginName + ' · ' + p.name) + '</option>';
    });
    return html + '</select>';
  }

  return '<!doctype html><html><head><meta name="viewport" content="width=device-width,initial-scale=1">' +
    '<style>' +
    'body{font-family:-apple-system,Segoe UI,Roboto,sans-serif;margin:0;background:#07080b;color:#f0f3f9}' +
    '.wrap{max-width:480px;margin:0 auto;padding:24px 20px 36px}' +
    'h1{font-size:22px;font-weight:800;margin:0 0 4px}' +
    '.sub{color:#8c99ad;font-size:13px;margin:0 0 18px}' +
    'label{display:block;font-size:11px;font-weight:700;text-transform:uppercase;letter-spacing:.08em;color:#8c99ad;margin:16px 0 6px}' +
    'select{width:100%;padding:12px;border-radius:11px;border:1px solid #262e42;background:#121620;color:#fff;font-size:15px}' +
    '.note{font-size:12px;color:#6c768d;margin-top:6px;line-height:1.4}' +
    '.save{margin-top:24px;width:100%;padding:14px;border:none;border-radius:13px;background:#38bdf8;color:#03121a;font-size:16px;font-weight:800;cursor:pointer}' +
    '</style></head><body><div class="wrap">' +
    '<h1>Modular Bento</h1>' +
    '<p class="sub">Extra-tall Antonio + Manifest v2 Plugin Complications</p>' +
    '<label>Left Slot</label>' + slotSelect(0) +
    '<label>Center Slot</label>' + slotSelect(1) +
    '<label>Right Slot</label>' + slotSelect(2) +
    '<p class="note">' + pluginOpts.length + ' plugin source' + (pluginOpts.length === 1 ? '' : 's') + ' discovered on your phone. Auto mode falls back to Watch Battery, Steps, and Week # when offline.</p>' +
    '<label>Bottom Layout</label>' +
    '<select id="layout">' +
      '<option value="0"' + (cfg.layout === 0 ? ' selected' : '') + '>Bento Pill Tiles (Default)</option>' +
      '<option value="1"' + (cfg.layout === 1 ? ' selected' : '') + '>Circular Gauges</option>' +
      '<option value="2"' + (cfg.layout === 2 ? ' selected' : '') + '>Swiss Hairline Columns</option>' +
    '</select>' +
    '<label>Color Theme</label>' +
    '<select id="theme">' +
      '<option value="0"' + (cfg.theme === 0 ? ' selected' : '') + '>Obsidian Blue (Default)</option>' +
      '<option value="1"' + (cfg.theme === 1 ? ' selected' : '') + '>Ultra Orange</option>' +
      '<option value="2"' + (cfg.theme === 2 ? ' selected' : '') + '>Tesla Crimson</option>' +
      '<option value="3"' + (cfg.theme === 3 ? ' selected' : '') + '>Daylight Paper</option>' +
    '</select>' +
    '<label>Date Format</label>' +
    '<select id="datefmt">' +
      '<option value="0"' + (cfg.dateFmt === 0 ? ' selected' : '') + '>TUE · DEC 30</option>' +
      '<option value="1"' + (cfg.dateFmt === 1 ? ' selected' : '') + '>DEC 30</option>' +
      '<option value="2"' + (cfg.dateFmt === 2 ? ' selected' : '') + '>30 DEC</option>' +
    '</select>' +
    '<button type="button" class="save" onclick="save()">Save &amp; Sync</button>' +
    '</div><script>' +
    'function parseSlot(id){var v=document.getElementById(id).value;if(v.indexOf("plugin:")===0){var p=v.slice(7).split("|");return {mode:0,category:p[0],item:p[1],property:"",label:p[2]||""};}return {mode:parseInt(v.slice(5),10)||0,category:"",item:"",property:"",label:""};}' +
    'function save(){var out={theme:parseInt(document.getElementById("theme").value,10)||0,layout:parseInt(document.getElementById("layout").value,10)||0,dateFmt:parseInt(document.getElementById("datefmt").value,10)||0,slots:[parseSlot("slot0"),parseSlot("slot1"),parseSlot("slot2")]};var rt=(location.href.match(/[?&]return_to=([^&#]*)/)||[])[1];var base=rt?decodeURIComponent(rt):"pebblejs://close#";location.href=base+encodeURIComponent(JSON.stringify(out));}' +
    '</scr' + 'ipt></body></html>';
}

if (typeof Pebble !== 'undefined' && Pebble.addEventListener) {
  Pebble.addEventListener('ready', function () {
    sendConfigToWatch(getConfig());
    startSubscriptions();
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
    getConfig: getConfig,
    saveConfig: saveConfig,
    shortLabelFromKey: shortLabelFromKey,
    extractPluginShape: extractPluginShape,
    buildPluginOptions: buildPluginOptions,
    buildConfigHtml: buildConfigHtml,
    startSubscriptions: startSubscriptions
  };
}
