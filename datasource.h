#include <Arduino.h>
#include <HttpClient.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

struct Event {
  String summary;
  unsigned char colorId;
  String startTime;
};

struct Task {
  String id;
  String title;
  String parent;
  String position;
  String notes;
};

class Datasource {
public:
  Datasource(String rtoken, String cid, String csecret, String calid, String tid);
  bool getData(String calendarFrom);
  bool getEvents(HttpClient httpClient, String calendarFrom);
  bool getTasks(HttpClient httpClient);
  String getErrorMsg(void);
  Event* getEventList(void);
  unsigned char getEventNumber(void);
  Task* getTaskList(void);
  unsigned char getTaskNumber(void);

private:
  String accessToken;
  String refreshToken;
  String clientId;
  String clientSecret;
  String errorMsg;
  String calendarId;
  String tasklistId;
  Event events[10];
  unsigned char numberOfEvents = 0;
  Task tasks[10];
  unsigned char numberOfTasks = 0;
  WiFiClientSecure wifi;
  bool getToken();
  JsonDocument getEventsFilter();
  JsonDocument getTasksFilter();
  void addTaskToList(Task t);
  void addChildToList(Task t);
};