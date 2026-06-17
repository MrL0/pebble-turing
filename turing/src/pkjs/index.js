var Clay = require('pebble-clay');
var clayConfig = require('./config');
var customClay = require('./custom-clay');
var clay = new Clay(clayConfig, customClay);

var WEATHER_REFRESH_MS = 30 * 60 * 1000;

function sendWeather(tempC, precipPct) {
  Pebble.sendAppMessage({
    'WEATHER_TEMP': tempC,
    'WEATHER_PRECIP': precipPct
  });
}

// Precipitation probability for the current hour (hourly series).
function currentPrecip(data) {
  if (!data.hourly || !data.hourly.precipitation_probability) return 0;
  var times = data.hourly.time;
  var hour = data.current.time.slice(0, 13);   // "YYYY-MM-DDTHH"
  for (var i = 0; i < times.length; ++i) {
    if (times[i].slice(0, 13) === hour) {
      return data.hourly.precipitation_probability[i];
    }
  }
  return data.hourly.precipitation_probability[0];
}

function fetchWeather(lat, lon) {
  var url = 'https://api.open-meteo.com/v1/forecast' +
            '?latitude=' + lat + '&longitude=' + lon +
            '&current=temperature_2m' +
            '&hourly=precipitation_probability' +
            '&timezone=auto&forecast_days=1';

  var xhr = new XMLHttpRequest();
  xhr.open('GET', url, true);
  xhr.timeout = 15000;
  xhr.onload = function() {
    try {
      var data = JSON.parse(xhr.responseText);
      var temp = Math.round(data.current.temperature_2m);
      sendWeather(temp, currentPrecip(data));
    } catch (e) {
      console.log('weather parse error: ' + e);
    }
  };
  xhr.onerror = function() { console.log('weather request failed'); };
  xhr.send();
}

function updateWeather() {
  if (!navigator.geolocation) return;
  navigator.geolocation.getCurrentPosition(
    function(pos) { fetchWeather(pos.coords.latitude, pos.coords.longitude); },
    function(err) { console.log('geolocation error: ' + err.message); },
    { timeout: 15000, maximumAge: 600000 }
  );
}

Pebble.addEventListener('ready', function() {
  updateWeather();
  setInterval(updateWeather, WEATHER_REFRESH_MS);
});
