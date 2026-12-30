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

describe('Modular Bento PKJS', function () {
  test('getConfig defaults to Obsidian Blue + Bento Pill Tiles + Auto slots', function () {
    var m = load({});
    var cfg = m.getConfig();
    expect(cfg.theme).toBe(0);
    expect(cfg.layout).toBe(0);
    expect(cfg.dateFmt).toBe(0);
    expect(cfg.slots).toHaveLength(3);
    expect(cfg.slots[0].mode).toBe(0);
  });

  test('extractPluginShape handles numericValue (percent & range), shortText, and longText', function () {
    var m = load({});
    expect(m.extractPluginShape({
      properties: { battery: { numericValue: { value: 84, unit: '%' }, shortText: { text: '84%' } } }
    }, 'battery')).toEqual({ label: 'BAT', value: '84%', pct: 84 });

    expect(m.extractPluginShape({
      properties: { uv_index: { numericValue: { value: 3, min: 0, max: 10, unit: '' } } }
    }, 'uv_index')).toEqual({ label: 'UV', value: '3', pct: 30 });

    expect(m.extractPluginShape({
      properties: { temperature: { shortText: { text: '72°F' } } }
    })).toEqual({ label: 'WX', value: '72°F', pct: -1 });

    expect(m.extractPluginShape({
      properties: { event: { longText: { text: 'Standup Meeting' } } }
    })).toEqual({ label: 'CAL', value: 'Standu', pct: -1 });

    expect(m.extractPluginShape({}, 'x')).toBeNull();
  });

  test('buildPluginOptions & buildConfigHtml render discovered plugins', function () {
    var m = load({});
    var plugins = [{
      displayName: 'Tesla Complications',
      sources: {
        vehicle: { items: [{ key: 'battery', name: 'Battery %' }, { key: 'range', name: 'Range' }] }
      }
    }];
    var opts = m.buildPluginOptions(plugins);
    expect(opts).toHaveLength(2);
    expect(opts[0]).toEqual({
      pluginName: 'Tesla Complications',
      category: 'vehicle',
      item: 'battery',
      name: 'Battery %',
      label: 'BAT'
    });

    var html = m.buildConfigHtml(m.getConfig(), plugins);
    expect(html).toContain('Tesla Complications · Battery %');
    expect(html).toContain('2 plugin sources discovered');
    expect(html).toContain('Bento Pill Tiles (Default)');
    expect(html).toContain('Obsidian Blue (Default)');
  });

  test('startSubscriptions subscribes explicit plugin slot and sends AppMessage payload', function () {
    var capturedCb = null;
    var subMock = jest.fn(function (opts) {
      if (opts.category === 'vehicle' && opts.item === 'battery') capturedCb = opts.onData;
      return { unsubscribe: jest.fn() };
    });
    var cfg = {
      theme: 0, layout: 0, dateFmt: 0,
      slots: [
        { mode: 0, category: 'vehicle', item: 'battery', property: 'battery', label: 'EV' },
        { mode: 1, category: '', item: '', property: '', label: '' },
        { mode: 2, category: '', item: '', property: '', label: '' }
      ]
    };
    var m = load({ modular_cfg: JSON.stringify(cfg) }, { subscribeToSource: subMock });
    m.startSubscriptions();
    expect(subMock).toHaveBeenCalledTimes(1);
    capturedCb({
      validUntilMs: 1700000000000,
      instances: [{ properties: { battery: { numericValue: { value: 84, unit: '%' }, shortText: { text: '84%' } } } }]
    });
    expect(global.Pebble.sendAppMessage).toHaveBeenCalledWith(
      { SLOT0_LABEL: 'EV', SLOT0_VALUE: '84%', SLOT0_PCT: 84, SLOT0_EXPIRES: 1700000000 },
      expect.any(Function), expect.any(Function)
    );
  });
});
