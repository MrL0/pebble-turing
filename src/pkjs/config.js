// touchEnabled is baked in at build time from package.json's watchface flag
// (see wscript). The outer rows are only reachable by dragging, which only
// exists in watchapp/touch builds, so they are omitted from the config in
// watchface builds.
var flags = require('./build-flags');

// Two-digit fields available on every half.
var HALF_OPTIONS = [
  { "label": "Random", "value": "0" },
  { "label": "Day", "value": "1" },
  { "label": "Month", "value": "2" },
  { "label": "Week number", "value": "3" },
  { "label": "Battery %", "value": "4" },
  { "label": "Temperature", "value": "7" },
  { "label": "Rain risk % (12h)", "value": "8" },
  { "label": "Rain mm (12h)", "value": "9" }
];

// Left fields additionally offer "wide" 4-digit values that fill the whole
// row (and disable the matching right field).
var LEFT_OPTIONS = HALF_OPTIONS.concat([
  { "label": "Year (fills row)", "value": "5" },
  { "label": "Steps (fills row)", "value": "6" }
]);

// One configurable row: a heading plus its left (wide-capable) and right halves.
function rowSection(title, keyPrefix, leftDefault, rightDefault) {
  return {
    "type": "section",
    "items": [
      { "type": "heading", "defaultValue": title },
      {
        "type": "select",
        "messageKey": keyPrefix + "_LEFT",
        "label": "Left half",
        "defaultValue": leftDefault,
        "options": LEFT_OPTIONS
      },
      {
        "type": "select",
        "messageKey": keyPrefix + "_RIGHT",
        "label": "Right half",
        "defaultValue": rightDefault,
        "options": HALF_OPTIONS
      }
    ]
  };
}

var intro = "Each row around the time splits into a left and right half (two " +
  "digits each). A \"fills row\" choice on the left takes the whole row.";
if (flags.touchEnabled) {
  intro += " The outer rows (Outer Top and Outer Bottom) are revealed by dragging.";
}

var config = [
  { "type": "heading", "defaultValue": "Turing" },
  { "type": "text", "defaultValue": "A Slides-of-Time-style watchface for Pebble Time 2 and Pebble Round 2." },
  {
    "type": "section",
    "items": [
      { "type": "heading", "defaultValue": "Display fields" },
      { "type": "text", "defaultValue": intro }
    ]
  }
];

// Rows top-to-bottom around the time. The outer rows only exist with touch.
if (flags.touchEnabled) config.push(rowSection("Outer Top", "OUTER_TOP", "3", "4"));
config.push(rowSection("Top", "TOP", "1", "2"));
config.push({ "type": "section", "items": [ { "type": "text", "defaultValue": "··· Middle (time) ···" } ] });
config.push(rowSection("Bottom", "BOTTOM", "5", "0"));
if (flags.touchEnabled) config.push(rowSection("Outer Bottom", "OUTER_BOTTOM", "6", "0"));

config.push(
  {
    "type": "section",
    "items": [
      { "type": "heading", "defaultValue": "Appearance" },
      {
        "type": "select",
        "messageKey": "FONT_WEIGHT",
        "label": "Digit weight",
        "defaultValue": "1",
        "options": [
          { "label": "Normal", "value": "0" },
          { "label": "Faux-bold", "value": "1" },
          { "label": "Bold", "value": "2" }
        ]
      },
      {
        "type": "color",
        "messageKey": "BAR_COLOR",
        "label": "Bar color",
        "defaultValue": "FF0000"
      }
    ]
  },
  {
    "type": "section",
    "items": [
      { "type": "heading", "defaultValue": "Weather" },
      { "type": "text", "defaultValue": "Temperature and precipitation come from your phone's location (Open-Meteo)." },
      {
        "type": "select",
        "messageKey": "TEMP_UNIT",
        "label": "Temperature unit",
        "defaultValue": "C",
        "options": [
          { "label": "°C", "value": "C" },
          { "label": "°F", "value": "F" }
        ]
      },
      {
        "type": "select",
        "messageKey": "TEMP_STYLE",
        "label": "Temperature style",
        "description": "Marks the temperature with the bar color, so it's easy to tell from the other numbers.",
        "defaultValue": "0",
        "options": [
          { "label": "Normal", "value": "0" },
          { "label": "Block", "value": "1" },
          { "label": "Colored digits", "value": "2" }
        ]
      },
      {
        "type": "toggle",
        "messageKey": "TEMP_NEG_BLUE",
        "label": "Show negative temperatures in blue",
        "defaultValue": true
      }
    ]
  },
  {
    "type": "section",
    "items": [
      { "type": "heading", "defaultValue": "Power" },
      { "type": "text", "defaultValue": "The sliding-digit animation wakes the watch for about a second every minute. Turning it off (always, or just at low battery) noticeably extends battery life; digits then snap into place instead of rolling." },
      {
        "type": "toggle",
        "messageKey": "DISABLE_ANIM",
        "label": "Disable digit animation",
        "defaultValue": false
      },
      {
        "type": "toggle",
        "messageKey": "LOW_POWER_ANIM",
        "label": "Disable animation below 15% battery",
        "defaultValue": true
      }
    ]
  },
  {
    "type": "section",
    "items": [
      { "type": "heading", "defaultValue": "Bluetooth" },
      {
        "type": "toggle",
        "messageKey": "BT_INVERT",
        "label": "Invert colours when disconnected",
        "defaultValue": true
      }
    ]
  },
  {
    "type": "section",
    "items": [
      { "type": "heading", "defaultValue": "Reset" },
      { "type": "text", "defaultValue": "Restore every setting to its default. Press Save afterwards to apply the reset to your watch." },
      { "type": "button", "id": "resetButton", "defaultValue": "Reset all settings to defaults", "primary": false }
    ]
  },
  { "type": "submit", "defaultValue": "Save" }
);

module.exports = config;
