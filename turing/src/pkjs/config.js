var ROW_OPTIONS = [
  { "label": "Off", "value": "0" },
  { "label": "Date", "value": "1" },
  { "label": "Year", "value": "2" },
  { "label": "Week number", "value": "3" },
  { "label": "Battery %", "value": "4" },
  { "label": "Steps", "value": "5" }
];

module.exports = [
  { "type": "heading", "defaultValue": "Turing" },
  { "type": "text", "defaultValue": "A Slides-of-Time-style watchface for Pebble Time 2." },
  {
    "type": "section",
    "items": [
      { "type": "heading", "defaultValue": "Display rows" },
      {
        "type": "select",
        "messageKey": "TOP_ROW",
        "label": "Above the time",
        "defaultValue": "1",
        "options": ROW_OPTIONS
      },
      {
        "type": "select",
        "messageKey": "BOTTOM_ROW",
        "label": "Below the time",
        "defaultValue": "2",
        "options": ROW_OPTIONS
      },
      {
        "type": "select",
        "messageKey": "DATE_FORMAT",
        "label": "Date format",
        "defaultValue": "0",
        "options": [
          { "label": "Day · Month", "value": "0" },
          { "label": "Month · Day", "value": "1" }
        ]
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
