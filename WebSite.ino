void startWebServer()
{
    Serial.println("Starting Web server");

    server.on("/",                  handleRoot);
    server.on("/config",            handleConfigJson);
    server.on("/status",            handleStatusJson);
    server.on("/brightness",        handleBrightnessJson);
    server.on("/debug",             handleDebugText);
    server.on("/reset",             handleReset);
    server.on("/timezones.json",    handleGetTimezonesJson);
    server.on("/displayModes.json", handleGetDisplayModesJson);
    server.on("/dateFormats.json",  handleGetDateFormatsJson);
    server.on("/alarmSounds.json",  handleGetAlarmSoundsJson);
    server.on("/favicon.ico",       handleGetFavicon);
    server.onNotFound(              handleNotFound);

    server.begin();
}


// return content type and set headers based on type of file to be sent
String getContentTypeAndHeaders(String filename)
{
    String contentType;

    if (filename.endsWith(".ico") )
    {
        server.sendHeader("Cache-Control", "max-age=31536000, immutable");
        server.sendHeader("X-Content-Type-Options", "nosniff");

        contentType = "image/x-icon";
    }
    else
    {
        server.sendHeader("Cache-Control", "no-cache");
        server.sendHeader("X-Content-Type-Options", "nosniff");

        if (filename.endsWith(".html"))
        {
            contentType = "text/html; charset=utf-8";
        }

        else if (filename.endsWith(".css"))
        {
            contentType = "text/css; charset=utf-8";
        }

        else if (filename.endsWith(".json"))
        {
            contentType = "application/json; charset=utf-8";
        }

        else
        {
            contentType = "text/plain; charset = utf-8";
        }
    }

    return (contentType);
}


// handles reading a file from LittleFS
bool handleFileRead(String path)
{
    // assume success
    bool bReturn = true;

    Serial.println("handleFileRead: " + path);

    // if a folder is requested, send the index file
    if (path.endsWith("/")) path += "index.html";

    // if the file exists as a compressed archive
    if (LittleFS.exists(path + ".gz"))
    {
        // use the compressed verion
        path += ".gz";
    }

    // if the file exists
    if (LittleFS.exists(path))
    {
        // get the MIME type and set headers
        String contentType = getContentTypeAndHeaders(path);

        // send the file to the client
        File file = LittleFS.open(path, "r");
        size_t sent = server.streamFile(file, contentType);
        file.close();

        Serial.printf("Sent %d byte file: %s\n", sent, path.c_str());
    }
    else
    {
        String message = "404: Not Found - ";
        message += path;
        message += "\n";

        server.send(404, "text/plain; charset = utf-8", message);

        Serial.printf("File Not Found: %s\n", path.c_str());

        bReturn = false;
    }

    return (bReturn);
}


void handleRoot()
{
    // turn off buzzer
    buzzerOn = false;

    handleFileRead("/Config.html");
}


void handleConfigJson()
{
    switch (server.method())
    {
        case HTTP_GET:
            handleGetConfigJson();
            break;

        case HTTP_POST:
            handlePostConfigJson();
            break;

        default:
            server.send(405, "text/plain; charset = utf-8", "Method Not Allowed");
            break;
    }
}


void handleGetConfigJson()
{
    handleFileRead("/config.json");
}


void handlePostConfigJson()
{
    Serial.println("Web handlePostConfigJson");

    String previousDeviceName     = config.getDeviceName();
    String previousTimezone       = config.getTimezone();
    String previousDisplayMode    = config.getDisplayMode();
    String previousDateFormat     = config.getDateFormat();
    String previousAlarmSound     = config.getAlarmSound();
    String previousSnoozeTime     = config.getSnoozeTime();
    bool   previousAutoBrightness = config.getAutoBrightnessEnable();

    DynamicJsonDocument json(2048);

    deserializeJson(json, server.arg("plain"));
    loadSettingsFromJson(json);

    // write it out to the serial console
    serializeJson(json, Serial);
    Serial.println();

    saveSettings();

    String deviceName     = config.getDeviceName();
    String timezone       = config.getTimezone();
    String displayMode    = config.getDisplayMode();
    String dateFormat     = config.getDateFormat();
    String alarmSound     = config.getAlarmSound();
    String snoozeTime     = config.getSnoozeTime();
    bool   autoBrightness = config.getAutoBrightnessEnable();

    server.sendHeader("Cache-Control", "no-cache");
    server.sendHeader("X-Content-Type-Options", "nosniff");
    server.send(200, "text/plain; charset=utf-8");

    if (!deviceName.equalsIgnoreCase(previousDeviceName))
    {
        Serial.print("Device Name changed to: ");
        Serial.println(deviceName);
        MDNS.setHostname(deviceName);
        Serial.printf("mDNS responder now using name \'%s.local\'\n", deviceName.c_str());
        ArduinoOTA.setHostname(deviceName.c_str());
    }

    if (!timezone.equalsIgnoreCase(previousTimezone))
    {
        Serial.print("Timezone changed to: ");
        Serial.println(timezone);
        setup_timezone();
    }

    if (!displayMode.equalsIgnoreCase(previousDisplayMode))
    {
        Serial.print("Display Mode changed to: ");
        Serial.println(displayMode);
    }


    if (!dateFormat.equalsIgnoreCase(previousDateFormat))
    {
        Serial.print("Date Format changed to: ");
        Serial.println(dateFormat);
    }

    if (!alarmSound.equalsIgnoreCase(previousAlarmSound))
    {
        Serial.print("Alarm Sound changed to: ");
        Serial.println(alarmSound);
    }

    if (!snoozeTime.equalsIgnoreCase(previousSnoozeTime))
    {
        Serial.print("Snooze Time changed to: ");
        Serial.println(snoozeTime);
    }

    if (autoBrightness != previousAutoBrightness)
    {
        Serial.print("Auto Brightness changed to: ");
        Serial.println(autoBrightness ? "enabled" : "disabled");
    }
}


void handleStatusJson()
{
    char tempBuffer[64];

    DynamicJsonDocument doc(2048);

    doc["SSID"] = WiFi.SSID();
    doc["IP"]   = WiFi.localIP().toString();
    doc["RSSI"] = WiFi.RSSI();

    uint8_t tempHr  = currentHour;
    uint8_t tempMin = currentMinute;
    uint8_t tempSec = currentSecond;
    switch (config.getDisplayModeNumber())
    {
        // 12 hour display modes
        case TIME_MODE_12_SOLID_COLON:
        case TIME_MODE_12_SOLID_COLON_AM_LED:
        case TIME_MODE_12_SOLID_COLON_PM_LED:
        case TIME_MODE_12_BLINKING_COLON_ALWAYS:
        case TIME_MODE_12_BLINKING_COLON_AM:
        case TIME_MODE_12_BLINKING_COLON_PM:
            {
                String AM_PM_string = (tempHr < 12) ? "AM" : "PM";
                if (tempHr == 0)
                {
                    tempHr = 12;
                }
                if (tempHr >= 13)
                {
                    tempHr -= 12;
                }
                sprintf(tempBuffer, "%u:%02u:%02u %s", tempHr, tempMin, tempSec, AM_PM_string);
            }
            break;

        // else must be 24 hour mode
        default:
        case TIME_MODE_24_SOLID_COLON:
        case TIME_MODE_24_BLINKING_COLON:
            sprintf(tempBuffer, "%02u:%02u:%02u", tempHr, tempMin, tempSec);
            break;
    }
    strftime(&tempBuffer[strlen(tempBuffer)], (sizeof(tempBuffer) - strlen(tempBuffer)), "\n%A\n", &currentTimeInfo);
    switch (config.getDateFormatNumber())
    {
        case DATE_FORMAT_MM_DD_YYYY:
            strftime(&tempBuffer[strlen(tempBuffer)], (sizeof(tempBuffer) - strlen(tempBuffer)), "%b ", &currentTimeInfo);
            sprintf(&tempBuffer[strlen(tempBuffer)], "%d, %d", currentTimeInfo.tm_mday, (1900 + currentTimeInfo.tm_year));
            break;

        case DATE_FORMAT_DD_MM_YYYY:
            sprintf(&tempBuffer[strlen(tempBuffer)], "%d ", currentTimeInfo.tm_mday);
            strftime(&tempBuffer[strlen(tempBuffer)], (sizeof(tempBuffer) - strlen(tempBuffer)), "%b %Y", &currentTimeInfo);
            break;
    }
    doc["TIME"] = tempBuffer;

    if (!updatedByNTP)
    {
        sprintf(tempBuffer, "Overdue");
    }
    else
    {
        unsigned long msecSinceLastUpdate = millis() - last_NTP_Update;
        if (msecSinceLastUpdate > TIME_UPDATE_INTERVAL)
        {
            strcpy(tempBuffer, "Overdue");
        }
        else
        {
            unsigned long secondsToNTP = (TIME_UPDATE_INTERVAL - msecSinceLastUpdate) / 1000;
            unsigned long minutesToNTP = secondsToNTP / 60;
            unsigned long hoursToNTP   = minutesToNTP / 60;
            unsigned long daysToNTP    = hoursToNTP   / 24;
            secondsToNTP %= 60;
            minutesToNTP %= 60;
            hoursToNTP   %= 24;
            if (daysToNTP > 0)
            {
                sprintf(tempBuffer, "%u day, %u hr, %u min, %u sec",
                        (unsigned int)daysToNTP, (unsigned int)hoursToNTP, (unsigned int)minutesToNTP, (unsigned int)secondsToNTP);
            }
            else if (hoursToNTP > 0)
            {
                sprintf(tempBuffer, "%u hr, %u min, %u sec",
                        (unsigned int)hoursToNTP, (unsigned int)minutesToNTP, (unsigned int)secondsToNTP);
            }
            else if (minutesToNTP > 0)
            {
                sprintf(tempBuffer, "%u min, %u sec",
                        (unsigned int)minutesToNTP, (unsigned int)secondsToNTP);
            }
            else
            {
                sprintf(tempBuffer, "%u sec",
                        (unsigned int)secondsToNTP);
            }
        }
    }
    doc["NTP"] = tempBuffer;

    doc["RESET"] = lastResetTime;

    doc["BRIGHTNESS"] = currentBrightness;

    String buffer;
    serializeJson(doc, buffer);

    server.sendHeader("Cache-Control", "no-cache");
    server.sendHeader("X-Content-Type-Options", "nosniff");
    server.send(200, "application/json; charset=utf-8", buffer);
}


void handleBrightnessJson()
{
    Serial.println("Web handleBrightnessJson");

    DynamicJsonDocument json(128);

    deserializeJson(json, server.arg("plain"));

    uint8_t newBrightness = json["newBrightness"];
    if ((newBrightness >= MIN_BRIGHTNESS)  &&  (newBrightness <= MAX_BRIGHTNESS))
    {
        manualBrightness = newBrightness;
        setDisplayBrightness(manualBrightness, true);
    }

    server.sendHeader("Cache-Control", "no-cache");
    server.sendHeader("X-Content-Type-Options", "nosniff");
    server.send(200, "text/plain; charset=utf-8");
}


void handleDebugText()
{
    Serial.println(server.arg("plain"));

    server.sendHeader("Cache-Control", "no-cache");
    server.sendHeader("X-Content-Type-Options", "nosniff");
    server.send(200, "text/plain; charset=utf-8");
}


void handleReset()
{
    server.sendHeader("Cache-Control", "no-cache");
    server.sendHeader("X-Content-Type-Options", "nosniff");
    server.send(200, "text/plain; charset=utf-8");

    if (server.arg("plain").equalsIgnoreCase("ResetNow"))
    {
        delay(500);
        ESP.restart();
    }
}


void handleGetTimezonesJson()
{
    handleFileRead("/timezones.json");
}


void handleGetDisplayModesJson()
{
    handleFileRead("/displayModes.json");
}


void handleGetDateFormatsJson()
{
    handleFileRead("/dateFormats.json");
}


void handleGetAlarmSoundsJson()
{
    handleFileRead("/alarmSounds.json");
}


void handleGetFavicon()
{
    handleFileRead("/favicon.ico");
}


void handleNotFound()
{
    Serial.println("Web handleNotFound");

    String message = "Not Found Error\n\n";
    message += (server.method() == HTTP_GET) ? "GET URI: " : "POST URI: ";
    message += server.uri();
    message += "\n\nArgument Count: ";
    message += server.args();
    message += "\n";

    server.send(404, "text/plain; charset=utf-8", message);
}
