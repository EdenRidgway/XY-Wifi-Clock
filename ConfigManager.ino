void loadSettings()
{
    Serial.println("loadSettings started");

    ensureLittleFSStarted();

    File configFile = LittleFS.open("/config.json", "r");

    if (!configFile)
    {
        config.setDeviceName("");
        config.setTimezone("");
        config.setDisplayMode("");
        config.setDateFormat("");
        config.setAlarmSound("");
        config.setSnoozeTime("");
        config.setAutoBrightnessEnable(DEFAULT_AUTO_BRIGHTNESS_ENABLE);

        Serial.println("Failed to open config file for reading, using defaults");
        saveSettings();
    }
    else
    {
        DynamicJsonDocument doc(2048);
        deserializeJson(doc, configFile);
        configFile.close();

        // debug output
        serializeJson(doc, Serial);
        Serial.println();

        loadSettingsFromJson(doc);

        updateDataFromConfig();
    }

    Serial.print("Device name: ");
    Serial.println(config.getDeviceName());
    Serial.print("Timezone: ");
    Serial.println(config.getTimezone());
    Serial.print("Display Mode: ");
    Serial.println(config.getDisplayMode());
    Serial.print("Date Format: ");
    Serial.println(config.getDateFormat());
    Serial.print("Alarm Sound: ");
    Serial.println(config.getAlarmSound());
    Serial.print("Snooze Time: ");
    Serial.println(config.getSnoozeTime());
    Serial.print("Auto brightness: ");
    Serial.println(config.getAutoBrightnessEnable() ? "enabled" : "disabled");

    Serial.println("loadSettings complete");
}


// Loads the settings from a JSON document
void loadSettingsFromJson(DynamicJsonDocument json)
{
    Serial.println("loadSettingsFromJson");

    config.setDeviceName(json["deviceName"]);
    config.setTimezone(json["timezone"]);
    config.setDisplayMode(json["displayMode"]);
    config.setDateFormat(json["dateFormat"]);
    config.setAlarmSound(json["alarmSound"]);
    config.setSnoozeTime(json["snoozeTime"]);
    config.setAutoBrightnessEnable(json["autoBrightness"].as<bool>());

    if (json["dayBrightness"])
    {
        parseBrightnessAlarmConfig(json["dayBrightness"], config.dayBrightnessAlarm);
    }

    if (json["nightBrightness"])
    {
        parseBrightnessAlarmConfig(json["nightBrightness"], config.nightBrightnessAlarm);
    }

    if (json["alarms"])
    {
        auto jsonAlarms = json["alarms"].as<JsonArray>();
        int index = 0;
        for (JsonVariant jsonAlarm : jsonAlarms) {
            config.alarms[index].setEnable(jsonAlarm["enable"].as<bool>());
            config.alarms[index].setHour(jsonAlarm["hour"].as<byte>());
            config.alarms[index].setMinute(jsonAlarm["minute"].as<byte>());
            config.alarms[index].clearDaysOfWeek();

            auto jsonDaysOfWeek = jsonAlarm["daysOfWeek"].as<JsonArray>();
            int dayIndex = 1;

            config.alarms[index].clearDaysOfWeek();

            for (JsonVariant jsonDay : jsonDaysOfWeek) {
                bool isDayOfWeek = jsonDay.as<bool>();

                // Serial.print("Day of week ");
                // Serial.print(dayIndex);
                // Serial.print(" is ");
                // Serial.println(isDayOfWeek);

                if (isDayOfWeek) {
                    config.alarms[index].enableDayOfWeek(dayIndex);
                }

                dayIndex++;
            }

            index++;
        }
    }
}


// Set the brightness alarm config
void parseBrightnessAlarmConfig(JsonObject json, BrightnessAlarm* brightnessAlarm)
{
    brightnessAlarm->setBrightness(json["brightness"].as<byte>());
    brightnessAlarm->setHour(json["hour"].as<byte>());
    brightnessAlarm->setMinute(json["minute"].as<byte>());
}


// Converts a config to JSON
DynamicJsonDocument convertConfigToJson()
{
    Serial.println("convertConfigToJson");

    DynamicJsonDocument doc(2048);

    doc["deviceName"]     = config.getDeviceName();
    doc["timezone"]       = config.getTimezone();
    doc["displayMode"]    = config.getDisplayMode();
    doc["dateFormat"]     = config.getDateFormat();
    doc["alarmSound"]     = config.getAlarmSound();
    doc["snoozeTime"]     = config.getSnoozeTime();
    doc["autoBrightness"] = config.getAutoBrightnessEnable();

    doc["dayBrightness"]               = doc.createNestedObject();
    doc["dayBrightness"]["hour"]       = config.dayBrightnessAlarm->getHour();
    doc["dayBrightness"]["minute"]     = config.dayBrightnessAlarm->getMinute();
    doc["dayBrightness"]["brightness"] = config.dayBrightnessAlarm->getBrightness();

    doc["nightBrightness"]               = doc.createNestedObject();
    doc["nightBrightness"]["hour"]       = config.nightBrightnessAlarm->getHour();
    doc["nightBrightness"]["minute"]     = config.nightBrightnessAlarm->getMinute();
    doc["nightBrightness"]["brightness"] = config.nightBrightnessAlarm->getBrightness();

    JsonArray alarmsJson = doc.createNestedArray("alarms");

    for (Alarm& alarm : config.alarms)
    {
        JsonObject alarmJson = alarmsJson.createNestedObject();

        alarmJson["enable"] = alarm.getEnable();
        alarmJson["hour"]   = alarm.getHour();
        alarmJson["minute"] = alarm.getMinute();

        JsonArray daysOfWeek = alarmJson.createNestedArray("daysOfWeek");

        for (uint8_t day = 1; day <= 7; day++)
        {
            bool isDayOfWeekEnabled = alarm.isForDayOfWeek(day);
            daysOfWeek.add(isDayOfWeekEnabled);
        }
    }

    return doc;
}

void saveSettings()
{
    Serial.println("saveSettings");

    ensureLittleFSStarted();

    File configFile = LittleFS.open("/config.json", "w");

    if (configFile)
    {
        DynamicJsonDocument doc = convertConfigToJson();

        serializeJson(doc, configFile);

        // debug output
        serializeJson(doc, Serial);
        Serial.println();

        configFile.close();

        updateDataFromConfig();

        Serial.println("Settings saved");
    }
    else
    {
        Serial.println("Failed to open config file for writing");
    }
}
