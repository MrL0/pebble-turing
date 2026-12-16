var Clay = require('@rebble/clay');
var clayConfig = require('./config');
var customClay = require('./custom-clay');
var clay = new Clay(clayConfig, customClay);
var flags = require('./build-flags');   // { touchEnabled } baked in by wscript

var WEATHER_REFRESH_MS = 30 * 60 * 1000;
var PRECIP_HOURS = 12;

// Weather field values (must match src/c/turing.c / config.js).
var WEATHER_FIELDS = [7, 8, 9];   // temperature, rain risk %, rain mm

// The settings Clay persists to localStorage (clay.getSettings() is a parser for
// the webviewclosed response, not a getter, and throws when called with no args).
function storedSettings() {
  try { return JSON.parse(localStorage.getItem('clay-settings')) || {}; } catch (e) { return {}; }
}

// True if any of the row fields is currently set to a weather value.
function weatherNeeded() {
  var s = storedSettings();
  var keys = ['TOP_LEFT', 'TOP_RIGHT', 'BOTTOM_LEFT', 'BOTTOM_RIGHT'];
  // The outer rows only exist in touch builds; ignore any stale value a prior
  // watchapp config may have left in clay-settings so a watchface build doesn't
  // keep fetching weather for a row it no longer shows.
  if (flags.touchEnabled) {
    keys = keys.concat(['OUTER_TOP_LEFT', 'OUTER_TOP_RIGHT',
                        'OUTER_BOTTOM_LEFT', 'OUTER_BOTTOM_RIGHT']);
  }
  for (var i = 0; i < keys.length; ++i) {
    if (WEATHER_FIELDS.indexOf(parseInt(s[keys[i]], 10)) >= 0) return true;
  }
  return false;
}

function sendWeather(temp, riskPct, rainMm) {
  Pebble.sendAppMessage({
    'WEATHER_TEMP': temp,
    'WEATHER_PRECIP_PCT': riskPct,
    'WEATHER_PRECIP_MM': rainMm
  });
}

// Sentinel sent for every weather field when a fetch can't complete (no
// location, network/timeout error, or an unparseable response). The watch
// renders it as "EE" rather than the scrambled fallback digits. Must match
// WEATHER_ERR in src/c/turing.c.
var WEATHER_FAIL = 999;
function sendWeatherFailed() {
  sendWeather(WEATHER_FAIL, WEATHER_FAIL, WEATHER_FAIL);
}

// Index of the current hour within the hourly series.
function hourIndex(data) {
  var times = data.hourly.time;
  var hour = data.current.time.slice(0, 13);   // "YYYY-MM-DDTHH"
  for (var i = 0; i < times.length; ++i) {
    if (times[i].slice(0, 13) === hour) return i;
  }
  return 0;
}

// Total rainfall (mm) over the next PRECIP_HOURS, rounded.
function rainMm(data, idx) {
  var arr = data.hourly.precipitation;
  if (!arr) return 0;
  var sum = 0;
  for (var i = idx; i < idx + PRECIP_HOURS && i < arr.length; ++i) {
    sum += arr[i] || 0;
  }
  return Math.round(sum);
}

// Highest precipitation probability (%) over the next PRECIP_HOURS.
function rainRisk(data, idx) {
  var arr = data.hourly.precipitation_probability;
  if (!arr) return 0;
  var max = 0;
  for (var i = idx; i < idx + PRECIP_HOURS && i < arr.length; ++i) {
    if (arr[i] > max) max = arr[i];
  }
  return max;
}

function fetchWeather(lat, lon) {
  var url = 'https://api.open-meteo.com/v1/forecast' +
            '?latitude=' + lat + '&longitude=' + lon +
            '&current=temperature_2m' +
            (storedSettings().TEMP_UNIT === 'F' ? '&temperature_unit=fahrenheit' : '') +
            '&hourly=precipitation,precipitation_probability' +
            '&timezone=auto&forecast_days=2';

  var xhr = new XMLHttpRequest();
  xhr.open('GET', url, true);
  xhr.timeout = 15000;
  xhr.onload = function() {
    try {
      var data = JSON.parse(xhr.responseText);
      var idx = hourIndex(data);
      var temp = Math.round(data.current.temperature_2m);
      sendWeather(temp, rainRisk(data, idx), rainMm(data, idx));
    } catch (e) {
      console.log('weather parse error: ' + e);
      sendWeatherFailed();
    }
  };
  xhr.onerror = function() { console.log('weather request failed'); sendWeatherFailed(); };
  xhr.ontimeout = function() { console.log('weather request timed out'); sendWeatherFailed(); };
  xhr.send();
}

function updateWeather() {
  if (!weatherNeeded()) return;
  if (!navigator.geolocation) { sendWeatherFailed(); return; }
  navigator.geolocation.getCurrentPosition(
    function(pos) { fetchWeather(pos.coords.latitude, pos.coords.longitude); },
    function(err) { console.log('geolocation error: ' + err.message); sendWeatherFailed(); },
    { timeout: 15000, maximumAge: 600000 }
  );
}

Pebble.addEventListener('ready', function() {
  updateWeather();
  setInterval(updateWeather, WEATHER_REFRESH_MS);
});

// Refresh right away when the user changes which fields are shown. This relies
// on Clay's own 'webviewclosed' handler (registered by `new Clay(...)` above)
// running first and persisting the new selection to localStorage['clay-settings'],
// which weatherNeeded() then reads. Keep the Clay bootstrap ahead of this listener.
Pebble.addEventListener('webviewclosed', updateWeather);
