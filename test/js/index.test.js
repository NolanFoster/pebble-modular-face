var path = require('path');
var mocks = require('./helpers/mocks');

var INDEX = path.resolve(__dirname, '../../src/pkjs/index.js');

function load(storage, extraPebble) {
  global.localStorage = mocks.makeLocalStorage(storage || {});
  global.Pebble = Object.assign(mocks.makePebble(), extraPebble || {});
  global.console = { log: function () {} };
  jest.resetModules();
  return require(INDEX);
}

describe('Simple Modular PKJS', function () {
  test('getConfig defaults to soft tap trigger + medium sensitivity and migrates legacy flickMode 2 -> Off', function () {
    var m = load({});
    var cfg = m.getConfig();
    expect(cfg.theme).toBe(0);
    expect(cfg.layout).toBe(0);
    expect(cfg.tileBg).toBe(0);
    expect(cfg.clockColor).toBe(0);
    expect(cfg.colonColor).toBe(0);
    expect(cfg.dateColor).toBe(0);
    expect(cfg.dateFmt).toBe(0);
    expect(cfg.flickMode).toBe(0);
    expect(cfg.pageTrigger).toBe(0);
    expect(cfg.triggerSens).toBe(1);
    expect(cfg.slots).toHaveLength(5);
    expect(cfg.slots[0].mode).toBe(0);
    expect(cfg.slots[0].style).toBe(0);
    expect(cfg.slots[4].mode).toBe(0);

    var legacy = {
      theme: 1,
      layout: 2,
      dateFmt: 1,
      flickMode: 2,
      slots: [
        { mode: 1, style: 1, category: '', item: '', property: '', label: '' },
        { mode: 2, style: 0, category: '', item: '', property: '', label: '' },
        { mode: 4, style: 2, category: '', item: '', property: '', label: '' }
      ]
    };
    var m2 = load({ modular_cfg: JSON.stringify(legacy) });
    var cfg2 = m2.getConfig();
    expect(cfg2.theme).toBe(1);
    expect(cfg2.flickMode).toBe(2);
    expect(cfg2.pageTrigger).toBe(4);
    expect(cfg2.triggerSens).toBe(1);
    expect(cfg2.slots).toHaveLength(5);
    expect(cfg2.slots[0].mode).toBe(1);
    expect(cfg2.slots[2].mode).toBe(4);
    expect(cfg2.slots[3].mode).toBe(0);
    expect(cfg2.slots[4].style).toBe(0);
  });

  test('extractPluginShape handles numericValue, shortText, full longText, timestamp, boolean, and icon/image bitmaps', function () {
    var m = load({});

    expect(m.extractPluginShape({
      properties: { battery: { numericValue: { value: 84, unit: '%' }, shortText: { text: '84%' } } }
    }, 'battery', 0)).toEqual({ isImage: false, label: 'BAT', value: '84%', pct: 84 });

    expect(m.extractPluginShape({
      properties: { uv_index: { numericValue: { value: 3, min: 0, max: 10, unit: '' } } }
    }, 'uv_index', 0)).toEqual({ isImage: false, label: 'UV', value: '3', pct: 30 });

    expect(m.extractPluginShape({
      properties: { temperature: { shortText: { text: '72°F' } } }
    }, 'temperature', 0)).toEqual({ isImage: false, label: 'WX', value: '72°F', pct: -1 });

    // Full longText preserved (no 6-char truncation)
    expect(m.extractPluginShape({
      properties: { condition: { longText: { text: 'Partly cloudy' } } }
    }, 'condition', 0)).toEqual({ isImage: false, label: 'WX', value: 'Partly cloudy', pct: -1 });

    expect(m.extractPluginShape({
      properties: { event: { longText: { text: 'Standup Meeting' } } }
    }, 'event', 0)).toEqual({ isImage: false, label: 'CAL', value: 'Standup Meeting', pct: -1 });

    expect(m.extractPluginShape({
      properties: { active: { boolean: { value: true } } }
    }, 'active', 0)).toEqual({ isImage: false, label: 'ACTIVE', value: 'ON', pct: 100 });

    var tsShape = m.extractPluginShape({
      properties: { starts_at: { timestamp: { value: 1700000000 } } }
    }, 'starts_at', 0);
    expect(tsShape.label).toBe('CAL');
    expect(tsShape.value).toMatch(/^\d{1,2}:\d{2}$/);

    // Icon shape returned in Auto (0) and Icon (1) modes, suppressed in Text (2) mode
    var condInst = {
      properties: {
        condition: {
          shortText: { text: 'Cloudy' },
          icon: { width: 2, height: 2, palette: 'AAEA', pixels: 'EQA=' }
        }
      }
    };
    expect(m.extractPluginShape(condInst, 'condition', 0)).toEqual({
      isImage: true,
      label: 'WX',
      value: 'Cloudy',
      pct: -1,
      bitmap: { width: 2, height: 2, palette: 'AAEA', pixels: 'EQA=' }
    });
    expect(m.extractPluginShape(condInst, 'condition', 2)).toEqual({
      isImage: false,
      label: 'WX',
      value: 'Cloudy',
      pct: -1
    });

    // Icon mode finds sibling bitmap when requested property only has numericValue
    var siblingInst = {
      properties: {
        temperature: { numericValue: { value: 68, unit: '°F' } },
        condition: { icon: { width: 2, height: 2, palette: 'AAEA', pixels: 'EQA=' } }
      }
    };
    var sib = m.extractPluginShape(siblingInst, 'temperature', 1);
    expect(sib.isImage).toBe(true);
    expect(sib.value).toBe('68°F');

    expect(m.extractPluginShape({}, 'x', 0)).toBeNull();
  });

  test('buildPluginOptions & buildConfigHtml parse PebbleOS 2.0 array sources and render Wrist Flick + Page 1/2', function () {
    var m = load({});
    var plugins = [{
      name: 'Weather',
      sources: [{
        category: 'weather',
        items: ['location'],
        properties: {
          name: ['shortText'],
          temperature: ['numericValue', 'shortText'],
          condition: ['icon', 'shortText', 'longText'],
          hourly_temperature: ['series.numericValue']
        }
      }]
    }];

    var opts = m.buildPluginOptions(plugins);
    expect(opts).toHaveLength(2);
    expect(opts[0]).toMatchObject({
      pluginName: 'Weather',
      category: 'weather',
      item: 'location',
      property: 'temperature',
      hasNumeric: true,
      hasIcon: false,
      label: 'WX'
    });
    expect(opts[1]).toMatchObject({
      pluginName: 'Weather',
      category: 'weather',
      item: 'location',
      property: 'condition',
      hasIcon: true,
      label: 'WX'
    });

    var html = m.buildConfigHtml(m.getConfig(), plugins);
    expect(html).toContain('Page Switching Trigger');
    expect(html).toContain('Soft Finger Tap on Watch (Default)');
    expect(html).toContain('Gentle Wrist Tilt (No Snapping)');
    expect(html).toContain('Auto-Cycle Every Minute (Zero Motion)');
    expect(html).toContain('Hardware Flick (Pebble Native)');
    expect(html).toContain('Trigger Sensitivity');
    expect(html).toContain('Light');
    expect(html).toContain('Medium (Default)');
    expect(html).toContain('Firm');
    expect(html).toContain('Page 1 (Default)');
    expect(html).toContain('Page 2 (2 Centered Complications)');
    expect(html).toContain('id="slot4"');
    expect(html).not.toContain('id="slot5"');
    expect(html).toContain('Weather · Temperature [num, text]');
    expect(html).toContain('Weather · Condition [icon, text]');
    expect(html).toContain('Icon / Image');
    expect(html).toContain('Text / Value');
    expect(html).toContain('2 plugin sources discovered');
    expect(html).toContain('Bento Pill Tiles (Default)');
    expect(html).toContain('Tile Background');
    expect(html).toContain('Outline Only (Default)');
    expect(html).toContain('Borderless Clean');
    expect(html).toContain('Filled Card');
    expect(html).toContain('Clock Color');
    expect(html).toContain('Colon Color');
    expect(html).toContain('Date Color');
    expect(html).toContain('Sky Blue');
    expect(html).toContain('Emerald');
    expect(html).toContain('Crimson');
    expect(html).toContain('Obsidian Blue (Default)');
  });

  test('startSubscriptions handles preferences/complications index, requests iconPixelSize, and sends 4-bpp bitmap bytes', function () {
    var captured = {};
    var plugins = [{
      name: 'Weather',
      sources: [{
        category: 'weather',
        items: ['location'],
        properties: {
          condition: ['icon', 'shortText']
        }
      }]
    }];
    var subMock = jest.fn(function (opts) {
      captured[opts.category + '/' + opts.item] = opts;
      return { unsubscribe: jest.fn() };
    });
    var sendMock = jest.fn(function (dict, ok) { if (ok) ok(); });
    var cfg = {
      theme: 0, layout: 0, dateFmt: 0, flickMode: 0,
      slots: [
        { mode: 0, style: 0, category: '', item: '', property: '', index: 0, label: '' },
        { mode: 1, style: 1, category: '', item: '', property: '', index: 0, label: '' },
        { mode: 2, style: 0, category: '', item: '', property: '', index: 0, label: '' },
        { mode: 3, style: 0, category: '', item: '', property: '', index: 0, label: '' },
        { mode: 5, style: 0, category: '', item: '', property: '', index: 0, label: '' },
        { mode: 1, style: 0, category: '', item: '', property: '', index: 0, label: '' }
      ]
    };

    var m = load(
      { modular_cfg: JSON.stringify(cfg) },
      {
        subscribeToSource: subMock,
        enumeratePlugins: function () { return plugins; },
        sendAppMessage: sendMock
      }
    );

    m.startSubscriptions();
    expect(captured['preferences/complications']).toBeDefined();

    captured['preferences/complications'].onData({
      instances: [{
        properties: {
          category: { shortText: { text: 'weather' } },
          item: { shortText: { text: 'location' } },
          property: { shortText: { text: 'condition' } },
          index: { numericValue: { value: 1 } }
        }
      }]
    });

    expect(captured['weather/location']).toBeDefined();
    expect(captured['weather/location'].iconPixelSize).toEqual({ w: 32, h: 32 });

    captured['weather/location'].onData({
      validUntilMs: 1700000000000,
      instances: [
        { properties: { condition: { shortText: { text: 'First' } } } },
        {
          properties: {
            condition: {
              shortText: { text: 'Sunny' },
              icon: { width: 2, height: 2, palette: 'AP8=', pixels: 'EQA=' }
            }
          }
        }
      ]
    });

    expect(sendMock).toHaveBeenCalledWith(
      {
        IMG_SLOT: 0,
        IMG_WIDTH: 2,
        IMG_HEIGHT: 2,
        IMG_PALETTE: [0, 255],
        IMG_PIXELS: [17, 0],
        IMG_LABEL: 'WX',
        IMG_FALLBACK: 'Sunny',
        IMG_EXPIRES: 1700000000
      },
      expect.any(Function),
      expect.any(Function)
    );
  });

  test('startSubscriptions sends indexed SLOT_IDX payload and skips Page 2 when flickMode is Off', function () {
    var callbacks = {};
    var subMock = jest.fn(function (opts) {
      callbacks[opts.category + '/' + opts.item] = opts.onData;
      return { unsubscribe: jest.fn() };
    });
    var sendMock = jest.fn(function (dict, ok) { if (ok) ok(); });
    var cfg = {
      theme: 0, layout: 0, dateFmt: 0, flickMode: 0,
      slots: [
        { mode: 0, style: 2, category: 'vehicle', item: 'battery', property: 'battery', index: 0, label: 'EV' },
        { mode: 1, style: 0, category: '', item: '', property: '', index: 0, label: '' },
        { mode: 2, style: 0, category: '', item: '', property: '', index: 0, label: '' },
        { mode: 0, style: 2, category: 'vehicle', item: 'range', property: 'range', index: 0, label: 'RNG' },
        { mode: 5, style: 0, category: '', item: '', property: '', index: 0, label: '' },
        { mode: 1, style: 0, category: '', item: '', property: '', index: 0, label: '' }
      ]
    };

    var m = load({ modular_cfg: JSON.stringify(cfg) }, { subscribeToSource: subMock, sendAppMessage: sendMock });
    m.startSubscriptions();
    // Both Page 1 slot 0 and Page 2 slot 3 subscribed when flickMode is 0
    expect(subMock).toHaveBeenCalledTimes(2);

    callbacks['vehicle/battery']({
      validUntilMs: 1700000000000,
      instances: [{ properties: { battery: { numericValue: { value: 84, unit: '%' }, shortText: { text: '84%' } } } }]
    });
    expect(sendMock).toHaveBeenCalledWith(
      { SLOT_IDX: 0, SLOT_LABEL: 'EV', SLOT_VALUE: '84%', SLOT_PCT: 84, SLOT_EXPIRES: 1700000000, SLOT_ICON: m.ICONS.BAT },
      expect.any(Function),
      expect.any(Function)
    );

    callbacks['vehicle/range']({
      validUntilMs: 1700000000000,
      instances: [{ properties: { range: { shortText: { text: '240 mi' } } } }]
    });
    expect(sendMock).toHaveBeenCalledWith(
      { SLOT_IDX: 3, SLOT_LABEL: 'RNG', SLOT_VALUE: '240 mi', SLOT_PCT: -1, SLOT_EXPIRES: 1700000000, SLOT_ICON: m.ICONS.NONE },
      expect.any(Function),
      expect.any(Function)
    );

    // When pageTrigger is Off (4), Page 2 slots are skipped
    subMock.mockClear();
    cfg.pageTrigger = 4;
    m.saveConfig(cfg);
    m.startSubscriptions();
    expect(subMock).toHaveBeenCalledTimes(1);
    expect(subMock.mock.calls[0][0].item).toBe('battery');

    // Auto-Cycle (2) still subscribes Page 2 slots
    subMock.mockClear();
    cfg.pageTrigger = 2;
    m.saveConfig(cfg);
    m.startSubscriptions();
    expect(subMock).toHaveBeenCalledTimes(2);
  });

  test('inferSlotIcon selects state-aware icons for weather, battery, locks, music, finance, and booleans', function () {
    var m = load({});
    var I = m.ICONS;

    // Weather condition inferred from sibling condition property on temperature slot
    expect(m.inferSlotIcon('weather', 'location', 'temperature',
      { properties: { condition: { shortText: { text: 'Heavy Rain' } } } }, '58°F', -1, null)).toBe(I.WX_RAIN);
    expect(m.inferSlotIcon('weather', 'location', 'temperature',
      { properties: { condition: { shortText: { text: 'Thunderstorm' } } } }, '64°F', -1, null)).toBe(I.WX_STORM);
    expect(m.inferSlotIcon('weather', 'location', 'temperature',
      { properties: { condition: { shortText: { text: 'Light Snow' } } } }, '28°F', -1, null)).toBe(I.WX_SNOW);
    expect(m.inferSlotIcon('weather', 'location', 'temperature',
      { properties: { condition: { shortText: { text: 'Partly Cloudy' } } } }, '70°F', -1, null)).toBe(I.WX_PARTLY);
    expect(m.inferSlotIcon('weather', 'location', 'temperature',
      { properties: { condition: { shortText: { text: 'Overcast' } } } }, '62°F', -1, null)).toBe(I.WX_CLOUD);
    expect(m.inferSlotIcon('weather', 'location', 'temperature',
      { properties: { condition: { shortText: { text: 'Clear' } } } }, '75°F', -1, null)).toBe(I.WX_SUN);

    // Battery normal vs charging
    expect(m.inferSlotIcon('phone', 'phone_state', 'battery_level',
      { properties: { charging: { boolean: { value: false } } } }, '87%', 87, null)).toBe(I.BAT);
    expect(m.inferSlotIcon('phone', 'phone_state', 'battery_level',
      { properties: { charging: { boolean: { value: true } } } }, '87%', 87, null)).toBe(I.BAT_CHARGING);

    // Locks
    expect(m.inferSlotIcon('vehicle', 'car', 'locked', null, 'Locked', -1, { boolean: { value: true } })).toBe(I.LOCKED);
    expect(m.inferSlotIcon('vehicle', 'car', 'locked', null, 'Unlocked', -1, { boolean: { value: false } })).toBe(I.UNLOCKED);

    // Music play vs pause
    expect(m.inferSlotIcon('music', 'track', 'title',
      { properties: { playing: { boolean: { value: true } } } }, 'Song', -1, null)).toBe(I.MUSIC_PLAY);
    expect(m.inferSlotIcon('music', 'track', 'title',
      { properties: { playing: { boolean: { value: false } } } }, 'Song', -1, null)).toBe(I.MUSIC_PAUSE);

    // Finance up vs down
    expect(m.inferSlotIcon('finance', 'stock', 'day_change_percent', null, '+2.4%', -1, { numericValue: { value: 2.4 } })).toBe(I.TREND_UP);
    expect(m.inferSlotIcon('finance', 'stock', 'day_change_percent', null, '-1.2%', -1, { numericValue: { value: -1.2 } })).toBe(I.TREND_DOWN);

    // Generic boolean on/off
    expect(m.inferSlotIcon('home', 'light', 'on', null, 'ON', 100, { boolean: { value: true } })).toBe(I.STATE_ON);
    expect(m.inferSlotIcon('home', 'light', 'on', null, 'OFF', 0, { boolean: { value: false } })).toBe(I.STATE_OFF);
  });
});
