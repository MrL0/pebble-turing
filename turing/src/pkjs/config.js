// Two-digit fields available on every half.
var HALF_OPTIONS = [
  { "label": "Random", "value": "0" },
  { "label": "Day", "value": "1" },
  { "label": "Month", "value": "2" },
  { "label": "Week number", "value": "3" },
  { "label": "Battery %", "value": "4" },
  { "label": "Temperature °C", "value": "7" },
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

module.exports = [
  { "type": "heading", "defaultValue": "Turing" },
  { "type": "text", "defaultValue": "A Slides-of-Time-style watchface for Pebble Time 2." },
  {
    "type": "section",
    "items": [
      { "type": "heading", "defaultValue": "Display fields" },
      { "type": "text", "defaultValue": "Each row around the time splits into a left and right half (two digits each). A \"fills row\" choice on the left takes the whole row. Rows are listed top-to-bottom; the outer rows (lines 2 & 6) are revealed by dragging." }
    ]
  },
  rowSection("Outer top (line 2)", "OUTER_TOP", "3", "4"),
  rowSection("Top (line 3)", "TOP", "1", "2"),
  { "type": "section", "items": [ { "type": "text", "defaultValue": "··· TIME (line 4) ···" } ] },
  rowSection("Bottom (line 5)", "BOTTOM", "5", "0"),
  rowSection("Outer bottom (line 6)", "OUTER_BOTTOM", "6", "0"),
  {
    "type": "section",
    "items": [
      { "type": "heading", "defaultValue": "Digits" },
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
      }
    ]
  },
  {
    "type": "section",
    "items": [
      { "type": "heading", "defaultValue": "Weather" },
      { "type": "text", "defaultValue": "Temperature and precipitation come from your phone's location (Open-Meteo)." },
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
];
