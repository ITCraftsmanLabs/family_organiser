//#include <sstream>
#include "datasource.h"

Datasource::Datasource(String rtoken, String cid, String csecret, String calid, String tid) {
  refreshToken = rtoken;
  clientId = cid;
  clientSecret = csecret;
  calendarId = calid;
  tasklistId = tid;
}

String Datasource::getErrorMsg() {
  return errorMsg;
}

bool Datasource::getData(String calendarFrom) {
  wifi.setInsecure();
  Serial.println("Getting the token");
  if (!getToken()) {
    return false;
  }
  Serial.println("Got the token");
  HttpClient httpClient = HttpClient(wifi, "www.googleapis.com", 443);
  httpClient.connectionKeepAlive();
  Serial.println("Getting the events");
  if (!getEvents(httpClient, calendarFrom)) {
    return false;
  }
  Serial.println("Got the events");
  Serial.println("Getting the tasks");
  if (!getTasks(httpClient)) {
    return false;
  }
  Serial.println("Got the tasks");
  return true;
}

bool Datasource::getEvents(HttpClient httpClient, String calendarFrom) {
  unsigned char idx = 0;
  JsonDocument doc;
  do {
    int maxResults = min(10, 10 - idx);
    httpClient.stop();
    httpClient.beginRequest();
    String path = "/calendar/v3/calendars/" + calendarId + "/events?singleEvents=true&orderBy=startTime&timeMin=";
    path += calendarFrom;
    path += "&maxResults=";
    path += maxResults;
    if (doc["nextPageToken"].is<String>()) {
      path += "&pageToken=";
      path += doc["nextPageToken"].as<const char*>();
    }
    httpClient.get(path);
    httpClient.sendHeader("Authorization: Bearer " + accessToken);
    httpClient.endRequest();

    int statusCode = httpClient.responseStatusCode();
    if(statusCode != 200) {
      errorMsg = "Failed to get calendar events: " + String(statusCode);
      Serial.println(errorMsg);
      return false;
    }
    httpClient.skipResponseHeaders();
    deserializeJson(doc, httpClient, DeserializationOption::Filter(getEventsFilter()));
    JsonArray items = doc["items"].as<JsonArray>();
    for(JsonObject obj : items) {
      if (obj["colorId"].is<String>()) {
        events[idx].colorId = obj["colorId"].as<unsigned char>();
      } else {
        events[idx].colorId = 0;
      }
      events[idx].summary = obj["summary"].as<String>();
      events[idx].startTime = obj["start"]["dateTime"].as<String>();
      idx++;
    }
  } while (idx < 10 and doc["nextPageToken"].is<String>());
  numberOfEvents = idx;
  return true;
}

bool Datasource::getTasks(HttpClient httpClient) {
  unsigned char childidx = 0;
  JsonDocument doc;
  Task childtasks[30];
  do {
    httpClient.stop();
    httpClient.beginRequest();
    String path = "/tasks/v1/lists/" + tasklistId + "/tasks?showCompleted=False&maxResults=10";
    if (doc["nextPageToken"].is<String>()) {
      path += "&pageToken=";
      path += doc["nextPageToken"].as<const char*>();
    }
    httpClient.get(path);
    httpClient.sendHeader("Authorization: Bearer " + accessToken);
    httpClient.endRequest();

    int statusCode = httpClient.responseStatusCode();
    if(statusCode != 200) {
      errorMsg = "Failed to get tasks: " + String(statusCode);
      Serial.println(errorMsg);
      return false;
    }
    httpClient.skipResponseHeaders();
    deserializeJson(doc, httpClient, DeserializationOption::Filter(getTasksFilter()));
    JsonArray items = doc["items"].as<JsonArray>();
    for(JsonObject obj : items) {
      Task t;
      t.id = obj["id"].as<String>();
      t.title = obj["title"].as<String>();
      t.position = obj["position"].as<String>();
      if (obj["notes"].is<String>()) {
        t.notes = obj["notes"].as<String>();
      } else {
        t.notes = "";
      }
      if (obj["parent"].is<String>()) {
        t.parent = obj["parent"].as<String>();
        if (childidx < 30) {
          childtasks[childidx] = t;
          childidx++;
        }
      } else {
        addTaskToList(t);
      }
    }
  } while (doc["nextPageToken"].is<String>());
  for (int i=0; i < childidx; i++) {
    addChildToList(childtasks[i]);
  }
  return true;
}

void Datasource::addTaskToList(Task t) {
  bool inserted = false;
  Task move;
  for (unsigned char i=0; i < numberOfTasks; i++) {
    if (!inserted && t.position < tasks[i].position) {
      inserted = true;
      move = tasks[i];
      tasks[i] = t;
      if (numberOfTasks < (sizeof(tasks)/sizeof(*tasks))) {
        numberOfTasks++;
      }
      continue;
    }
    if (inserted) {
      Task temp = tasks[i];
      tasks[i] = move;
      move = temp;
    }
  }
  if (!inserted && numberOfTasks < (sizeof(tasks)/sizeof(*tasks))) {
    tasks[numberOfTasks] = t;
    numberOfTasks++;
  }
}

void Datasource::addChildToList(Task t) {
  bool inserted = false;
  Task move;
  for (unsigned char i = 1; i < numberOfTasks; i++) {
    if (!inserted && (t.parent == tasks[i - 1].id || t.parent == tasks[i - 1].parent) && (tasks[i].parent != t.parent || t.position < tasks[i].position)) {
      inserted = true;
      move = tasks[i];
      tasks[i] = t;
      if (numberOfTasks < (sizeof(tasks)/sizeof(*tasks))) {
        numberOfTasks++;
      }
      continue;
    }
    if (inserted) {
      Task temp = tasks[i];
      tasks[i] = move;
      move = temp;
    }
  }
}

bool Datasource::getToken() {
  HttpClient idClient = HttpClient(wifi, "oauth2.googleapis.com", 443);
  String contentType = "application/x-www-form-urlencoded";
  String body = "client_id=" + clientId + "&client_secret=" + clientSecret + "&grant_type=refresh_token&refresh_token=" + refreshToken;
  idClient.beginRequest();
  idClient.post("/token", contentType, body);
  idClient.endRequest();  

  int statusCode = idClient.responseStatusCode();
  if (statusCode == 200) {
    JsonDocument doc;
    idClient.skipResponseHeaders();
    deserializeJson(doc, idClient);
    accessToken = doc["access_token"].as<String>();
    idClient.stop();
    return true;
  } else {
    errorMsg = "Failed to get Google access token, status code: " + String(statusCode);
    Serial.println(errorMsg);
    idClient.stop();
    return false;
  }
}

JsonDocument Datasource::getEventsFilter() {
  JsonDocument filter;
  filter["nextPageToken"] = true;
  filter["items"][0]["summary"] = true;
  filter["items"][0]["colorId"] = true;
  filter["items"][0]["start"]["dateTime"] = true;
  filter["items"][0]["end"]["dateTime"] = true;
  return filter;
}

JsonDocument Datasource::getTasksFilter() {
  JsonDocument filter;
  filter["nextPageToken"] = true;
  filter["items"][0]["id"] = true;
  filter["items"][0]["title"] = true;
  filter["items"][0]["parent"] = true;
  filter["items"][0]["position"] = true;
  filter["items"][0]["notes"] = true;
  return filter;
}

Event* Datasource::getEventList() {
  return events;
}

unsigned char Datasource::getEventNumber() {
  return numberOfEvents;
}

Task* Datasource::getTaskList() {
  return tasks;
}

unsigned char Datasource::getTaskNumber() {
  return numberOfTasks;
}