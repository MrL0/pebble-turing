// Disable a row's right field while its left field holds a "wide" value
// (Year or Steps, value >= 5), which fills the whole row on its own.
module.exports = function() {
  var clayConfig = this;

  function sync(leftKey, rightKey) {
    var left = clayConfig.getItemByMessageKey(leftKey);
    var right = clayConfig.getItemByMessageKey(rightKey);
    var v = parseInt(left.get(), 10);
    if (v === 5 || v === 6) {   // Year / Steps fill the whole row
      right.disable();
    } else {
      right.enable();
    }
  }

  function syncAll() {
    sync('OUTER_TOP_LEFT', 'OUTER_TOP_RIGHT');
    sync('TOP_LEFT', 'TOP_RIGHT');
    sync('BOTTOM_LEFT', 'BOTTOM_RIGHT');
    sync('OUTER_BOTTOM_LEFT', 'OUTER_BOTTOM_RIGHT');
  }

  // Set every configurable field back to its declared default. Pressing Save
  // afterwards sends those defaults to the watch through the normal path.
  function resetToDefaults() {
    clayConfig.getAllItems().forEach(function(item) {
      var cfg = item.config || {};
      if (item.messageKey && typeof cfg.defaultValue !== 'undefined' &&
          typeof item.set === 'function') {
        item.set(cfg.defaultValue);
      }
    });
    syncAll();
  }

  clayConfig.on(clayConfig.EVENTS.AFTER_BUILD, function() {
    ['OUTER_TOP_LEFT', 'TOP_LEFT', 'BOTTOM_LEFT', 'OUTER_BOTTOM_LEFT'].forEach(function(key) {
      clayConfig.getItemByMessageKey(key).on('change', syncAll);
    });
    clayConfig.getItemById('resetButton').on('click', resetToDefaults);
    syncAll();
  });
};
