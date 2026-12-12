/**
 * PebbleKit JS for Pixel Bar (the same weather pipeline as Pixel Town)
 *
 * Fetches current weather + today's sunrise/sunset from Open-Meteo
 * (free, no API key) and sends them to the watch via AppMessage.
 *
 * Location comes from either the phone's GPS or a user-supplied ZIP code
 * (resolved to lat/lon via Zippopotam.us, also free and key-less).
 * Settings are edited on the phone through Clay.
 */

var Clay = require('@rebble/clay');
var clayConfig = require('./config');
var clay = new Clay(clayConfig);

var DEFAULT_ZIP = '10019';

// ---------------------------------------------------------------------------
// helpers
// ---------------------------------------------------------------------------

function xhrRequest(url, type, onOk, onErr) {
  var xhr = new XMLHttpRequest();
  xhr.timeout = 15000;
  xhr.onload = function () {
    if (this.status >= 200 && this.status < 300) onOk(this.responseText);
    else if (onErr) onErr('http ' + this.status);
  };
  xhr.onerror = function () { if (onErr) onErr('network error'); };
  xhr.ontimeout = function () { if (onErr) onErr('timeout'); };
  xhr.open(type, url);
  xhr.send();
}

// Clay persists the user's choices here.
function getSettings() {
  try {
    return JSON.parse(localStorage.getItem('clay-settings')) || {};
  } catch (e) {
    return {};
  }
}

// WMO codes 0-3 are four different skies and must not be collapsed:
//   0 clear sky  1 mainly clear  2 partly cloudy  3 overcast
// Reporting 'Cloudy' for code 1 meant a clear Dayton morning read as cloudy.
function weatherCodeToCondition(code) {
  // Kept to 9 characters or fewer: the status line is only 104px wide on the
  // 144px watches, and "66°F Partly Cloudy" ran straight through the battery
  // percentage on that size.
  if (code === 0) return 'Clear';
  if (code === 1) return 'Fair';
  if (code === 2) return 'Part Cldy';
  if (code === 3) return 'Overcast';
  if (code <= 48) return 'Fog';
  if (code <= 57) return 'Drizzle';
  if (code <= 67) return 'Rain';
  if (code <= 77) return 'Snow';
  if (code <= 82) return 'Showers';
  if (code <= 86) return 'Snow Shwr';
  if (code <= 99) return 'T-Storm';
  return 'Unknown';
}

// "2026-08-16T06:32" -> "06:32"
function extractTime(iso) {
  if (!iso || typeof iso !== 'string') return null;
  var idx = iso.indexOf('T');
  return idx === -1 ? iso : iso.substring(idx + 1);
}

// "2026-08-16T06:32" -> "2026-08-16"
function extractDate(iso) {
  if (!iso || typeof iso !== 'string') return null;
  var idx = iso.indexOf('T');
  return idx === -1 ? iso : iso.substring(0, idx);
}

function sendToPebble(dict) {
  Pebble.sendAppMessage(dict,
    function () { console.log('Sent: ' + JSON.stringify(dict)); },
    function () { console.log('Error sending to Pebble!'); }
  );
}

// ---------------------------------------------------------------------------
// location: phone GPS (default) or ZIP code
// ---------------------------------------------------------------------------

function locateByGps(onOk, onErr) {
  navigator.geolocation.getCurrentPosition(
    function (pos) { onOk(pos.coords.latitude, pos.coords.longitude); },
    function (err) { onErr('gps: ' + err.message); },
    { timeout: 15000, maximumAge: 60000 }
  );
}

function locateByZip(zip, onOk, onErr) {
  xhrRequest('https://api.zippopotam.us/us/' + encodeURIComponent(zip), 'GET',
    function (txt) {
      try {
        var place = JSON.parse(txt).places[0];
        onOk(parseFloat(place.latitude), parseFloat(place.longitude));
      } catch (e) {
        onErr('could not parse ZIP lookup');
      }
    },
    onErr);
}

function resolveLocation(onOk) {
  var s = getSettings();
  var zip = String(s.ZipCode === undefined ? DEFAULT_ZIP : s.ZipCode).trim();

  // GPS unless turned off: Clay stores nothing until the page is first saved.
  if (s.UseGPS !== false) {
    // Fall back to the ZIP if GPS is unavailable (denied, indoors, etc.)
    locateByGps(onOk, function (why) {
      console.log('GPS failed (' + why + '), falling back to ZIP ' + zip);
      locateByZip(zip || DEFAULT_ZIP, onOk, function (e) { console.log('ZIP failed: ' + e); });
    });
  } else {
    locateByZip(zip || DEFAULT_ZIP, onOk, function (why) {
      console.log('ZIP failed (' + why + '), falling back to GPS');
      locateByGps(onOk, function (e) { console.log('GPS failed: ' + e); });
    });
  }
}

// ---------------------------------------------------------------------------
// weather
// ---------------------------------------------------------------------------

function getWeather() {
  var s = getSettings();
  // Toggle defaults to Fahrenheit when the user has never opened settings.
  var useF = (s.TempUnit === undefined) ? true : !!s.TempUnit;

  resolveLocation(function (lat, lon) {
    var url = 'https://api.open-meteo.com/v1/forecast?' +
      'latitude=' + lat +
      '&longitude=' + lon +
      '&current=temperature_2m,weather_code,cloud_cover' +
      '&daily=sunrise,sunset' +
      '&temperature_unit=' + (useF ? 'fahrenheit' : 'celsius') +
      '&timezone=auto';

    xhrRequest(url, 'GET', function (txt) {
      var json = JSON.parse(txt);

      var srIso = json.daily && json.daily.sunrise ? json.daily.sunrise[0] : null;
      var ssIso = json.daily && json.daily.sunset ? json.daily.sunset[0] : null;
      var sunrise = extractTime(srIso);
      var sunset = extractTime(ssIso);

      // Above the Arctic Circle the sun may not set at all. Open-Meteo then
      // reports sunset on the FOLLOWING day (sunrise 00:00, sunset next-day
      // 00:00). Taking just the time part of both would collapse the day to
      // zero length and the watch would draw permanent night during 24h
      // daylight, so clamp sunset to the end of today instead.
      if (srIso && ssIso && extractDate(ssIso) !== extractDate(srIso)) {
        sunset = '23:59';
      }

      // cloud_cover is a straight 0-100 percentage. The WMO code only has
      // four buckets for the whole clear-to-overcast range, so the watch draws
      // the sky from this instead and keeps the code for rain, snow and storm.
      var cover = json.current.cloud_cover;
      var dict = {
        'TEMPERATURE': Math.round(json.current.temperature_2m),
        'CONDITIONS': weatherCodeToCondition(json.current.weather_code),
        'WEATHER_CODE': json.current.weather_code
      };
      if (typeof cover === 'number') dict.CLOUD_COVER = Math.round(cover);
      // Omit rather than send null — a null would throw and lose the whole
      // message, including the temperature that did arrive fine.
      if (sunrise) dict.SUNRISE = sunrise;
      if (sunset) dict.SUNSET = sunset;
      sendToPebble(dict);
    }, function (why) {
      console.log('Weather fetch failed: ' + why);
    });
  });
}

// Push the display preferences the watch needs to render itself. Clay also
// sends these on save, but the watch needs them on every launch too.
function sendSettingsToWatch() {
  var s = getSettings();
  var num = function (v, dflt) { return (v === undefined) ? dflt : (v ? 1 : 0); };
  sendToPebble({
    'TempUnit': num(s.TempUnit, 1),
    'TimeFormat': parseInt(s.TimeFormat === undefined ? '0' : s.TimeFormat, 10) || 0,
    'ShowBattery': num(s.ShowBattery, 1),
    'ShowCrowd': num(s.ShowCrowd, 1),
    'ShowWeather': num(s.ShowWeather, 1),
    'ShowHolidays': num(s.ShowHolidays, 1)
  });
}

// ---------------------------------------------------------------------------
// lifecycle
// ---------------------------------------------------------------------------

Pebble.addEventListener('ready', function () {
  console.log('PebbleKit JS ready!');
  sendSettingsToWatch();
  getWeather();
});

Pebble.addEventListener('appmessage', function (e) {
  if (e.payload['REQUEST_WEATHER']) getWeather();
});

// Clay persists and forwards the settings itself; this just re-fetches so a
// changed ZIP or unit takes effect immediately instead of at the next
// half-hour refresh.
Pebble.addEventListener('webviewclosed', function (e) {
  if (!e || !e.response) return;
  setTimeout(function () {
    sendSettingsToWatch();
    getWeather();
  }, 1000);
});
