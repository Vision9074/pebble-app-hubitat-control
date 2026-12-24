// Runs inside the settings page, on the phone's browser. Clay sends it there as
// text, so it can use nothing from outside itself: whatever it needs arrives in
// `this.meta.userData`.

module.exports = function () {
  var page = this;
  var data = page.meta.userData || {};
  var devices = data.devices || [];
  var EMPTY = { label: 'Empty', value: '' };

  // The device list goes over once and is shared by all sixteen pickers.
  function prepare(items) {
    for (var i = items.length - 1; i >= 0; i--) {
      if (items[i].items) {
        prepare(items[i].items);
      } else if (/^(hub|gen)(text)?$/.test(items[i].group || '')) {
        if (data.bw) items.splice(i, 1);
      } else if (items[i].group === 'bwnote') {
        if (!data.bw) items.splice(i, 1);
      } else if (items[i].group === 'tile') {
        items[i].options = [EMPTY].concat(devices);
      }
    }
  }
  prepare(page.config);

  function lum(n) {
    function part(shift) {
      var v = ((n >> shift) & 255) / 255;
      return v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4);
    }
    return 0.2126 * part(16) + 0.7152 * part(8) + 0.0722 * part(0);
  }

  function each(group, fn) {
    var items = page.getItemsByGroup(group);
    for (var i = 0; i < items.length; i++)
      fn(items[i]);
  }

  // Shows the chosen theme's colours only, and text colours only when they are
  // not being chosen automatically.
  function arrange() {
    var chosen = page.getItemByMessageKey('HubTheme').get();
    ['hub', 'gen'].forEach(function (theme) {
      var mine = theme === chosen;
      var auto = page.getItemByMessageKey('HubAuto_' + theme);
      each(theme, function (item) { item[mine ? 'show' : 'hide'](); });
      each(theme + 'text', function (item) {
        item[mine && auto && !auto.get() ? 'show' : 'hide']();

        var tile = page.getItemByMessageKey(item.config.messageKey.replace(/Text$/, ''));
        var a = lum(item.get()), b = lum(tile.get());
        var hard = (Math.max(a, b) + 0.05) / (Math.min(a, b) + 0.05) < 3;
        item.$element.select('.label').set('innerHTML', item.config.label +
          (hard ? '<br><small style="color:#FFAA55">Hard to read on this tile</small>' : ''));
      });
    });
  }

  // ---- refreshing the device list while the page is open ----

  // Before the first read there is nothing to choose from.
  function showTiles(any) {
    each('tile', function (item) { item[any ? 'show' : 'hide'](); });
    each('tilehelp', function (item) { item[any ? 'show' : 'hide'](); });
    each('notiles', function (item) { item[any ? 'hide' : 'show'](); });
  }

  // Swaps the choices in every picker and leaves what is chosen alone, saved or not.
  function fillTiles(list) {
    each('tile', function (item) {
      var select = item.$manipulatorTarget[0];
      var chosen = select.options[select.selectedIndex];
      var all = [EMPTY].concat(list);
      if (chosen && !all.some(function (d) { return d.value === chosen.value; }))
        all.push({ label: chosen.text, value: chosen.value });

      while (select.firstChild)
        select.removeChild(select.firstChild);
      all.forEach(function (d) {
        var option = document.createElement('option');
        option.value = d.value;
        option.className = 'item-select-option';
        option.appendChild(document.createTextNode(d.label));
        select.appendChild(option);
      });
      select.value = chosen ? chosen.value : '';
      item.trigger('change');
    });
  }

  // The read uses the saved settings, so it would mislead if these were edited.
  var HUB_KEYS = ['HubLocalUrl', 'HubCloudUrl', 'HubMode', 'HubCloudAvailable',
                  'HubVpn', 'HubVerifyLocal', 'HubShowSensors'];
  function hubValues() {
    return JSON.stringify(HUB_KEYS.map(function (key) {
      var item = page.getItemByMessageKey(key);
      return item ? item.get() : null;
    }));
  }

  // The Pebble app adds this to the page; older versions do not.
  function canAsk() {
    return !!(window.Pebble && window.Pebble.sendMessage);
  }

  // Runs then(reply), and says above Save when the app has gone from the watch:
  // the Pebble app would drop what is saved without a word.
  function ask(type, then) {
    window.Pebble.sendMessage('pkjs', { type: type }).then(function (reply) {
      reply = reply || {};
      // Reading the hub can take long enough to go unanswered; "open" cannot.
      var closed = /^no script called/.test(reply.error || '') ||
                   (type === 'open' && /did not answer$/.test(reply.error || ''));
      page.getItemById('closednote')[closed ? 'show' : 'hide']();
      if (then) then(reply, closed);
    });
  }

  function setUpRefresh() {
    var note = page.getItemById('refreshnote');
    var saved = hubValues();
    var busy = false;

    page.getItemById('closednote').hide();
    showTiles(data.count > 0);

    page.getItemById('refresh').on('click', function () {
      if (busy)
        return;
      if (hubValues() !== saved) {
        note.set('You have changed the hub settings on this page. Choose Save Settings first, then open this page again.');
        return;
      }
      if (!canAsk()) {
        note.set('This version of the Pebble app cannot refresh while the page is open. Choose Save Settings, wait a few seconds, then open this page again.');
        return;
      }

      busy = true;
      note.set('Reading your devices from the hub...');
      ask('devices', function (reply, closed) {
        busy = false;
        if (closed) {
          note.set('Hubitat Control has closed on the watch. Open it there again, then refresh.');
          return;
        }
        if (reply.error) {
          note.set('The list was not refreshed: ' + reply.error + '.');
          return;
        }

        var had = {};
        if (data.count) devices.forEach(function (d) { had[d.value] = d.label; });
        var added = reply.devices.filter(function (d) {
          return !had[d.value] || (/\(not found\)$/.test(had[d.value]) && had[d.value] !== d.label);
        }).length;
        fillTiles(reply.devices);
        showTiles(true);
        note.set(reply.count + (reply.count === 1 ? ' device' : ' devices') + ' found' +
          (!data.count ? '.' : added ? ', ' + added + ' new.' :
           ', none new. If one is missing, select it in the Maker API app on your hub, then refresh again.'));
        devices = reply.devices;
        data.count = reply.count;
      });
    });

    // Keeps the watch app open for as long as this page is, and notices if it
    // closes anyway.
    function stillHere() {
      if (canAsk() && !busy)
        ask('open');
    }
    setInterval(stillHere, 20000);
    document.addEventListener('visibilitychange', function () {
      if (!document.hidden)
        stillHere();
    });
  }

  page.on(page.EVENTS.AFTER_BUILD, function () {
    setUpRefresh();
    page.getItemByMessageKey('HubTheme').on('change', arrange);
    ['hub', 'gen'].forEach(function (theme) {
      var auto = page.getItemByMessageKey('HubAuto_' + theme);
      var reset = page.getItemById('reset_' + theme);
      if (auto)
        auto.on('change', arrange);
      each(theme, function (item) {
        if (item.config.type === 'color') item.on('change', arrange);
      });
      each(theme + 'text', function (item) { item.on('change', arrange); });
      if (reset)
        reset.on('click', function () {
          [theme, theme + 'text'].forEach(function (group) {
            each(group, function (item) {
              if (item.config.messageKey) item.set(item.config.defaultValue);
            });
          });
          arrange();
        });
    });
    arrange();
  });
};
