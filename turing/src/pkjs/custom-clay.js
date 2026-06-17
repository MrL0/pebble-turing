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
    sync('TOP_LEFT', 'TOP_RIGHT');
    sync('BOTTOM_LEFT', 'BOTTOM_RIGHT');
  }

  clayConfig.on(clayConfig.EVENTS.AFTER_BUILD, function() {
    clayConfig.getItemByMessageKey('TOP_LEFT').on('change', syncAll);
    clayConfig.getItemByMessageKey('BOTTOM_LEFT').on('change', syncAll);
    syncAll();
  });
};
