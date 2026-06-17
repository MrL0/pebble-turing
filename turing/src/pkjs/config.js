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

module.exports = [
  { "type": "heading", "defaultValue": "Turing" },
  { "type": "text", "defaultValue": "A Slides-of-Time-style watchface for Pebble Time 2." },
  {
    "type": "section",
    "items": [
      { "type": "heading", "defaultValue": "Display fields" },
      { "type": "text", "defaultValue": "The rows above and below the time split into a left and right half (two digits each). A \"fills row\" choice on the left takes the whole row." },
      {
        "type": "select",
        "messageKey": "TOP_LEFT",
        "label": "Top · left",
        "defaultValue": "1",
        "options": LEFT_OPTIONS
      },
      {
        "type": "select",
        "messageKey": "TOP_RIGHT",
        "label": "Top · right",
        "defaultValue": "2",
        "options": HALF_OPTIONS
      },
      {
        "type": "select",
        "messageKey": "BOTTOM_LEFT",
        "label": "Bottom · left",
        "defaultValue": "5",
        "options": LEFT_OPTIONS
      },
      {
        "type": "select",
        "messageKey": "BOTTOM_RIGHT",
        "label": "Bottom · right",
        "defaultValue": "0",
        "options": HALF_OPTIONS
      },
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
  { "type": "submit", "defaultValue": "Save" }
];
