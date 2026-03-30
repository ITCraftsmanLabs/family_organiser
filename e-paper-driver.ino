
#include <WiFi.h>
#include <RTClib.h>
#include <Timezone.h>
#include <SPI.h>
#include <GxEPD2_BW.h>
#include <U8g2_for_Adafruit_GFX.h>
#include <Wire.h>

#include "secrets.h"
#include "datasource.h"
#include "fonts.h"
#include "icons.h"

char ssid[] = WIFI_SSID;
char pass[] = WIFI_PWD;
int status = WL_IDLE_STATUS;

#define DATETIMEFORMAT "%d/%m/%Y %H:%M" // UK
#define EVENTTIMEFORMAT "%d/%m %H:%M" // UK
#define EVENTTIMESAMPLE "00/00 00:00" // UK
#define EVENTLABEL "Events" // UK
#define TASKLABEL "Tasks" // UK

#define PWR_PIN 8
#define DISPLAY_PWR_PIN 15
#define RGB_BUILTIN 48
#define SDA_PIN 17
#define SCL_PIN 18
#define BATTERY_PIN 9

#define MARGIN 10
#define MARGIN_RIGHT 15
#define PADDING 10
#define ROUNDNESS 10

#define GxEPD2_DISPLAY_CLASS GxEPD2_BW
#define GxEPD2_DRIVER_CLASS GxEPD2_1330_GDEM133T91
GxEPD2_DISPLAY_CLASS<GxEPD2_DRIVER_CLASS, 680> display(GxEPD2_DRIVER_CLASS(/*CS=*/ 4, /*DC=*/ 5, /*RST=*/ 6, /*BUSY=*/ 7));
U8G2_FOR_ADAFRUIT_GFX u8g2Fonts;

RTC_DS3231 rtc;
unsigned long timestamp = 0;

TimeChangeRule CEST = {"CEST", Last, Sun, Mar, 2, 120};
TimeChangeRule CET = {"CET", Last, Sun, Nov, 2, 60};
Timezone myTZ(CEST, CET);
TimeChangeRule *tcr;

bool success = false;
bool battery_low = false;
int battery_level = 1;
float vin = 0;
String errorMsg = "";
Datasource ds(REFRESH_TOKEN, CLIENT_ID, CLIENT_SECRET, CALENDAR_ID, TASKLIST_ID);

int font_height;
int font_descent;
int line_height;

bool checkBatteryVoltage() {
  analogReadResolution(12);
  analogSetAttenuation(ADC_6db);
  float reading = 0;
  for (int i = 0; i < 50; i++) {
    reading = reading + analogReadMilliVolts(BATTERY_PIN);
    delay(10);
  }
  reading = reading / 50;
  vin = reading / 0.1633;
  Serial.println(vin);
  if (vin > 6800) battery_level = 2;
  if (vin > 7600) battery_level = 3;
  return (vin > 6200);
}

bool startRTC() {
  if (rtc.begin()) {
    rtc.writeSqwPinMode(Ds3231SqwPinMode::DS3231_OFF);
    rtc.disable32K();
    rtc.disableAlarm(2);
    rtc.clearAlarm(1);
    rtc.clearAlarm(2);
    rtc.adjust(DateTime(timestamp));
    return true;
  }
  return false;
}

time_t getRTCTime() {
/*  DateTime now = rtc.now();
  return now.unixtime(); */
  return time(NULL);
}

void setNextAlarm() {
  DateTime now = rtc.now();
  DateTime alarm = now + TimeSpan(14400);
  rtc.setAlarm1(alarm, Ds3231Alarm1Mode::DS3231_A1_Date);
}

bool connectToWifi() {
  unsigned char i = 0;

  Serial.print(F("Attempting to connect to SSID: ")); 
  Serial.println(ssid);
  status = WiFi.begin(ssid, pass);
  while (status != WL_CONNECTED && i < 10) {
    i++;
    if (status != WL_CONNECTED) {
      delay(5000);
    }
    status = WiFi.status();
  }

  if (status != WL_CONNECTED) {
    return false;
  } else {
    return true;
  }
}

bool getTime() {
  configTime(0, 0, "pool.ntp.org");
  struct tm timeinfo;
  return getLocalTime(&timeinfo, 30000);
}

String getLocalNow() {
  char formatted[21];
  time_t tt = myTZ.toLocal(getRTCTime(), &tcr);
  tm * time = localtime(&tt);
  strftime(formatted, 30, DATETIMEFORMAT, time);
  return String(formatted);
}

String getEventTime(const char *timeString) {
  tm time;
  strptime(timeString, "%Y-%m-%dT%H:%M:%S", &time);
  char formatted[15];
  strftime(formatted, 30, EVENTTIMEFORMAT, &time);
  return String(formatted);
}

String getCalendarFrom() {
  DateTime localNow = DateTime(myTZ.toLocal(getRTCTime(), &tcr));
  DateTime localFrom = DateTime(localNow.year(), localNow.month(), localNow.day(), 0, 0 ,0);
  DateTime utcFrom = DateTime(myTZ.toUTC(localFrom.unixtime()));
  return utcFrom.timestamp() + "Z";
}

void turnOff() {
  Serial.println("Turning off");
  if (!battery_low) {
    setNextAlarm();
  }
  neopixelWrite(RGB_BUILTIN, 255, 0, 0);
  delay(500);
  neopixelWrite(RGB_BUILTIN, 0, 0, 0);
  delay(500);
  neopixelWrite(RGB_BUILTIN, 255, 0, 0);
  delay(500);
  neopixelWrite(RGB_BUILTIN, 0, 0, 0);
  digitalWrite(PWR_PIN, LOW);
}

void initDisplay() {
  pinMode(DISPLAY_PWR_PIN, OUTPUT);
  digitalWrite(DISPLAY_PWR_PIN, HIGH);
  SPI.begin(12, 13, 11, 4);
  display.init(115200, true, 2, false);
  display.setRotation(3);
  display.setFullWindow();
  u8g2Fonts.begin(display);
}

void shutdownDisplay() {
  display.hibernate();
  digitalWrite(DISPLAY_PWR_PIN, LOW);
}

void setFont(const uint8_t *font, int color) {
  u8g2Fonts.setFont(font);
  u8g2Fonts.setForegroundColor(color);
  u8g2Fonts.setFontMode(1);
}

void printText(int x, int y, const char *text, int max_width = 0) {
  int len = strlen(text);
  char buffer[len + 4];
  strcpy(buffer, text);
  if (max_width > 0) {
    while (u8g2Fonts.getUTF8Width(buffer) > max_width && len > 0) {
      len = len - 1;
      buffer[0] = 0;
      strncat(buffer, text, len);
      strncat(buffer, "...", 3);
    }
  }
  u8g2Fonts.setCursor(x, y);
  u8g2Fonts.print(buffer);
  u8g2Fonts.setCursor(x + 1, y);
  u8g2Fonts.print(buffer);
  u8g2Fonts.setCursor(x, y + 1);
  u8g2Fonts.print(buffer);
  u8g2Fonts.setCursor(x + 1, y + 1);
  u8g2Fonts.print(buffer);
}

void displayHeader() {
  display.fillRoundRect(MARGIN, MARGIN, display.width() - MARGIN - MARGIN_RIGHT, 2 * PADDING + font_height, ROUNDNESS, GxEPD_BLACK);
  setFont(u8g2_font_roboto_light24, 0xffffff);
  uint16_t battery_hight = line_height - 2;
  uint16_t battery_indicator_width = 15;
  uint16_t battery_width = 16 + 3 * battery_indicator_width;
  display.fillRect(MARGIN + PADDING, MARGIN + PADDING, battery_width, battery_hight, 0xffffff);
  display.fillRect(MARGIN + PADDING + battery_width, MARGIN + PADDING + 4, 3, battery_hight - 8, 0xffffff);
  display.fillRect(MARGIN + PADDING + 2, MARGIN + PADDING + 2, battery_width - 4, battery_hight - 4, 0x000000);
  for (uint8_t i = 0; i < battery_level; i++) {
    display.fillRect(MARGIN + PADDING + 5 + (i * (battery_indicator_width + 3)), MARGIN + PADDING + 5, battery_indicator_width, battery_hight - 10, 0xffffff);
  }
  String voltage = String(vin / 1000) + "V";
  printText(2 * MARGIN + PADDING + battery_width, MARGIN + PADDING + font_height, voltage.c_str());
  String now = getLocalNow();
  int width = u8g2Fonts.getUTF8Width(now.c_str());
  printText(display.width() - MARGIN_RIGHT - PADDING - width, MARGIN + PADDING + font_height, now.c_str());
  setFont(u8g2_font_roboto_light24, 0x000000);
}

void displayEvents(int y, int section_height) {
  display.drawRoundRect(MARGIN, y + MARGIN + 5, display.width() - MARGIN - MARGIN_RIGHT, section_height - 5, ROUNDNESS, GxEPD_BLACK);
  setFont(u8g2_font_roboto_medium24, 0x000000);
  int width = u8g2Fonts.getUTF8Width(EVENTLABEL);
  display.fillRect(MARGIN + 50, y + MARGIN - 5, width + 10, line_height + 2, GxEPD_WHITE);
  printText(MARGIN + 55, y + MARGIN + font_height - 5, EVENTLABEL);
  int time_width = u8g2Fonts.getUTF8Width(EVENTTIMESAMPLE);
  Event* events = ds.getEventList();
  uint8_t number = ds.getEventNumber();
  for (uint8_t i = 0; i < number && i < 10; i++) {
    int tx = MARGIN + PADDING;
    int ty = y + MARGIN + PADDING + 15 + font_height + (i * (line_height + 20));
    setFont(u8g2_font_roboto_medium24, 0x000000);
    printText(tx, ty, getEventTime(events[i].startTime.c_str()).c_str());
    setFont(u8g2_font_roboto_light24, 0x000000);
    const uint8_t *imagedata = 0; 
    switch (events[i].colorId) {
      case 1:
        imagedata = image_data_family;
        break;
      case 2:
        imagedata = image_data_dino;
        break;
      case 3:
        imagedata = image_data_cat;
        break;
      case 4:
        imagedata = image_data_ball;
        break;
      case 5:
        imagedata = image_data_parents;
        break;
      case 6:
        imagedata = image_data_chips;
        break;
    }
    if (imagedata != 0) {
      display.drawBitmap(tx + time_width + MARGIN, ty - font_height - 2, imagedata, 24, 24, GxEPD_BLACK);
    }
    int16_t text_start = tx + time_width + 29 + MARGIN;
    printText(text_start, ty, events[i].summary.c_str(), display.width() - MARGIN_RIGHT - PADDING - text_start);
    if (i + 1 < 10 && i + 1 < number) {
      display.drawFastHLine(MARGIN + PADDING + 20, y + MARGIN + PADDING + 15 + line_height + 7 + (i * (line_height + 20)), display.width() - MARGIN - MARGIN_RIGHT - 2 * PADDING - 40, GxEPD_BLACK);
    }
  }
}

void displayTasks(int y, int section_height) {
  display.drawRoundRect(MARGIN, y + MARGIN + 5, display.width() - MARGIN - MARGIN_RIGHT, section_height - 5, ROUNDNESS, GxEPD_BLACK);
  setFont(u8g2_font_roboto_medium24, 0x000000);
  int width = u8g2Fonts.getUTF8Width(TASKLABEL);
  display.fillRect(MARGIN + 50, y + MARGIN - 5, width + 10, line_height + 2, GxEPD_WHITE);
  printText(MARGIN + 55, y + MARGIN + font_height - 5, TASKLABEL);
  int sign_width = u8g2Fonts.getUTF8Width("»");
  Task* tasks = ds.getTaskList();
  uint8_t number = ds.getTaskNumber();
  for (uint8_t i = 0; i < number && i < 10; i++) {
    int tx = MARGIN + PADDING;
    int ty = y + MARGIN + PADDING + 15 + font_height + (i * (line_height + 20));
    setFont(u8g2_font_roboto_medium24, 0x000000);
    int16_t text_start;
    setFont(u8g2_font_roboto_light24, 0x000000);
    if (tasks[i].parent != "") {
      text_start = tx + 30;
    } else {
      printText(tx, ty, "»");
      text_start = tx + sign_width + 5;
    }
    printText(text_start, ty, tasks[i].title.c_str(), display.width() - MARGIN_RIGHT - PADDING - text_start);
    if (i + 1 < 10 && i + 1 < number) {
      int x;
      if (tasks[i].parent != "") {
        x = MARGIN + PADDING + 50;
      } else {
        x = MARGIN + PADDING + 20;
      }
      display.drawFastHLine(x, y + MARGIN + PADDING + 15 + line_height + 7 + (i * (line_height + 20)), display.width() - MARGIN - MARGIN_RIGHT - 2 * PADDING - 40, GxEPD_BLACK);
    }
  }
}

void displayResults() {
  initDisplay();
  display.firstPage();
  setFont(u8g2_font_roboto_light24, 0x000000);
  font_height = u8g2Fonts.getFontAscent();
  font_descent = u8g2Fonts.getFontDescent();
  line_height = u8g2Fonts.getFontAscent() - u8g2Fonts.getFontDescent();
  do {
    display.fillScreen(GxEPD_WHITE);
    if (success) {
      displayHeader();
      int y = MARGIN + 2 * PADDING + font_height;
      int section_height = (display.height() - y - (3 * MARGIN)) / 2;
      displayEvents(y, section_height);
      y = y + section_height + MARGIN;
      displayTasks(y, section_height);
    } else {
      Serial.println(F("Unsuccessful run, displaying error message:"));
      Serial.println(errorMsg);
      setFont(u8g2_font_roboto_light24, 0x000000);
      int y = (display.height() - 400 - line_height - 10) / 2;
      display.drawBitmap((display.width() - 400) / 2, y, image_data_warning, 400, 400, GxEPD_BLACK);
      y = y + 400 + 10 + font_height;
      printText((display.width() - u8g2Fonts.getUTF8Width(errorMsg.c_str())) / 2, y, errorMsg.c_str());
    }
  } while (display.nextPage());
  shutdownDisplay();
}

void setup() {
  pinMode(PWR_PIN, OUTPUT);
  digitalWrite(PWR_PIN, HIGH);
  Wire.begin(SDA_PIN, SCL_PIN);

  Serial.begin(115200);

  if (checkBatteryVoltage()) {
    if (connectToWifi()) {
      Serial.println(F("Wifi connection established"));
      if (getTime()) {
        if (startRTC()) {
          Serial.println("RTC module OK");
          if (!ds.getData(getCalendarFrom())) {
            errorMsg = ds.getErrorMsg();
            Serial.println("Did not get data");
          } else {
            success = true;
          }
        } else {
          errorMsg = "Failed to start the RTC module";
          Serial.println("RTC module not OK");
        }
      } else {
        errorMsg = "Failed to get time from NTP";
        Serial.println("Failed to get internet time");
      }
    } else {
      errorMsg = "Failed to connect to Wifi";
    }
  } else {
    errorMsg = "Battery is low";
    battery_low = true;
  }
  WiFi.mode(WIFI_OFF);
  displayResults();
  turnOff();
}

void loop() {
  delay(1000);
}  