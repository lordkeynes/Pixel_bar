module.exports = [
  {
    "type": "heading",
    "defaultValue": "Pixel Bar"
  },
  {
    "type": "text",
    "defaultValue": "Settings for the neighbourhood bar watchface."
  },
  {
    "type": "section",
    "items": [
      { "type": "heading", "defaultValue": "Units" },
      {
        "type": "toggle",
        "messageKey": "TempUnit",
        "label": "Use Fahrenheit",
        "description": "Off shows Celsius.",
        "defaultValue": true
      },
      {
        "type": "select",
        "messageKey": "TimeFormat",
        "label": "Time format",
        "defaultValue": "0",
        "options": [
          { "label": "Follow watch setting", "value": "0" },
          { "label": "12-hour", "value": "1" },
          { "label": "24-hour (military)", "value": "2" }
        ]
      }
    ]
  },
  {
    "type": "section",
    "items": [
      { "type": "heading", "defaultValue": "Location" },
      {
        "type": "toggle",
        "messageKey": "UseGPS",
        "label": "Use phone GPS",
        "description": "Off uses the ZIP code below.",
        "defaultValue": true
      },
      {
        "type": "input",
        "messageKey": "ZipCode",
        "label": "ZIP code",
        "defaultValue": "10019",
        "attributes": {
          "placeholder": "10019",
          "type": "text",
          "maxlength": "5"
        }
      }
    ]
  },
  {
    "type": "section",
    "items": [
      { "type": "heading", "defaultValue": "Display" },
      {
        "type": "toggle",
        "messageKey": "ShowBattery",
        "label": "Show battery",
        "defaultValue": true
      },
      {
        "type": "toggle",
        "messageKey": "ShowCrowd",
        "label": "Show crowd and peak time",
        "description": "How full the bar is right now, and when tonight peaks.",
        "defaultValue": true
      },
      {
        "type": "toggle",
        "messageKey": "ShowWeather",
        "label": "Show temperature",
        "description": "Rain and snow also thin out an ordinary night.",
        "defaultValue": true
      },
      {
        "type": "toggle",
        "messageKey": "ShowHolidays",
        "label": "Holiday decorations",
        "description": "Pennants, lights and hats for the big nights: St. Patrick's, Super Bowl, Mardi Gras, Cinco de Mayo, the Derby, the Fourth, Halloween, Blackout Wednesday, SantaCon, Christmas and New Year's Eve. The crowd still follows the calendar with this off.",
        "defaultValue": true
      }
    ]
  },
  {
    "type": "submit",
    "defaultValue": "Save Settings"
  }
];
