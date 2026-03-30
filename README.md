# IT Craftsman family organiser e-paper driver
The  code was made to run on an ESP32 S3 development board using Arduino IDE. It drives a Waveshare 13.3 inches black and white e-paper. It connects to WiFi and using the Google APIs, gets the events and tasks from the specified calendar and tasklist. It displays the results on the e-paper display.
## Used libraries
- [Arduino core for the ESP32 family of SoCs](https://github.com/espressif/arduino-esp32) v3.3.6
- [RTClib](https://github.com/adafruit/RTClib) v2.1.4
- [Timezone](https://github.com/JChristensen/Timezone) v1.2.6
- [GxEPD2](https://github.com/ZinggJM/GxEPD2) v1.6.6
- [U8g2_for_Adafruit_GFX](https://github.com/olikraus/U8g2_for_Adafruit_GFX) v1.8.0
## Features
- Connects to Wi-Fi
- Checks battery voltage and displays error message if the voltage level is low
- Connects to the Google APIs and gets the event and task data
- Displays the events and tasks on the e-paper display
- Handles the external RTC to disable and set the next alarm
