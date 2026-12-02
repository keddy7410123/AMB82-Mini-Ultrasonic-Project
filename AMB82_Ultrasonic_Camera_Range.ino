#include <Arduino.h>
#include <WiFi.h>
#include <VideoStream.h>
#include <lwip/sockets.h>

#include "Config.h"
#include "WebPage.h"

constexpr int CAMERA_CHANNEL = 0;
constexpr uint16_t HTTP_PORT = 80;
constexpr uint32_t MIN_PING_INTERVAL_MS = 80;
constexpr uint32_t ECHO_TIMEOUT_US = 25000;
constexpr uint32_t HTTP_TIMEOUT_MS = 2000;
constexpr size_t REQUEST_LIMIT = 2048;

VideoSetting videoSettings(VIDEO_VGA, CAM_FPS, VIDEO_JPEG, 1);
int listener = -1;

uint32_t measureDistanceMm() {
  static uint32_t lastPingMs = 0;
  const uint32_t elapsed = millis() - lastPingMs;
  if (elapsed < MIN_PING_INTERVAL_MS) {
    delay(MIN_PING_INTERVAL_MS - elapsed);
  }
  lastPingMs = millis();

  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(12);
  digitalWrite(TRIG_PIN, LOW);

  const uint32_t durationUs = pulseIn(ECHO_PIN, HIGH, ECHO_TIMEOUT_US);
  // 343 m/s at ~20 °C, divided by two for the round trip.
  const uint32_t mm = (durationUs * 343UL + 1000) / 2000;
  return mm >= 20 && mm <= 4000 ? mm : 0;
}

bool sendAll(int client, const void* data, size_t length) {
  const auto* bytes = static_cast<const uint8_t*>(data);
  const uint32_t started = millis();
  while (length > 0 && millis() - started < HTTP_TIMEOUT_MS) {
    const size_t chunk = length < 4096 ? length : 4096;
    const int sent = lwip_send(client, bytes, chunk, MSG_DONTWAIT);
    if (sent <= 0) {
      delay(5);
      continue;
    }
    bytes += sent;
    length -= sent;
  }
  return length == 0;
}

void sendResponse(int client, const char* status, const char* type,
                  const void* body, size_t length, uint32_t distanceMm = 0) {
  char header[224];
  const int count = snprintf(header, sizeof(header),
      "HTTP/1.1 %s\r\n"
      "Content-Type: %s\r\n"
      "Content-Length: %lu\r\n"
      "Cache-Control: no-store\r\n"
      "Connection: close\r\n"
      "X-Distance-Mm: %lu\r\n\r\n",
      status, type, static_cast<unsigned long>(length),
      static_cast<unsigned long>(distanceMm));
  if (count > 0 && static_cast<size_t>(count) < sizeof(header) &&
      sendAll(client, header, count)) {
    sendAll(client, body, length);
  }
}

void sendError(int client, const char* status, const char* message) {
  sendResponse(client, status, "text/plain; charset=utf-8", message, strlen(message));
}

void sendFrame(int client) {
  const uint32_t distanceMm = measureDistanceMm();
  uint32_t address = 0;
  uint32_t length = 0;
  Camera.getImage(CAMERA_CHANNEL, &address, &length);

  if (address == 0 || length == 0) {
    sendError(client, "503 Service Unavailable", "Camera frame unavailable");
    return;
  }
  const auto* jpeg = reinterpret_cast<const uint8_t*>(address);
  sendResponse(client, "200 OK", "image/jpeg", jpeg, length, distanceMm);
}

void handleRequest(int client) {
  char request[REQUEST_LIMIT + 1] = {};
  size_t used = 0;
  const uint32_t started = millis();
  while (strstr(request, "\r\n\r\n") == nullptr) {
    if (used == REQUEST_LIMIT) {
      sendError(client, "431 Request Header Fields Too Large", "Request too large");
      return;
    }
    if (millis() - started >= HTTP_TIMEOUT_MS) {
      return;
    }

    const int received = lwip_recv(client, request + used, REQUEST_LIMIT - used, 0);
    if (received <= 0) {
      return;
    }
    used += received;
    request[used] = '\0';
  }

  *strstr(request, "\r\n") = '\0';
  if (strncmp(request, "GET / ", 6) == 0) {
    sendResponse(client, "200 OK", "text/html; charset=utf-8", WEB_PAGE, sizeof(WEB_PAGE) - 1);
  } else if (strncmp(request, "GET /frame.jpg ", 15) == 0) {
    sendFrame(client);
  } else {
    sendError(client, "404 Not Found", "Not found");
  }
}

int startHttpServer() {
  const int socketFd = lwip_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (socketFd < 0) {
    return -1;
  }

  sockaddr_in address = {};
  address.sin_family = AF_INET;
  address.sin_port = htons(HTTP_PORT);
  address.sin_addr.s_addr = htonl(INADDR_ANY);
  if (lwip_bind(socketFd, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) < 0 ||
      lwip_listen(socketFd, 3) < 0) {
    lwip_close(socketFd);
    return -1;
  }
  return socketFd;
}

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT);
  digitalWrite(TRIG_PIN, LOW);
  pinMode(ECHO_PIN, INPUT);

  if (strcmp(wifiSsid, "YOUR_WIFI_SSID") == 0) {
    Serial.println("Set wifiSsid and wifiPassword in Config.h before uploading.");
    return;
  }

  Serial.println("Connecting to Wi-Fi...");
  while (WiFi.begin(wifiSsid, wifiPassword) != WL_CONNECTED) {
    Serial.println("Wi-Fi connection failed; retrying.");
    delay(3000);
  }

  Serial.println("Starting camera...");
  Camera.configVideoChannel(CAMERA_CHANNEL, videoSettings);
  Camera.videoInit();
  Camera.channelBegin(CAMERA_CHANNEL);

  listener = startHttpServer();
  if (listener < 0) {
    Serial.println("HTTP server failed to start. Reset the board to retry.");
    return;
  }
  Serial.print("Open http://");
  Serial.print(WiFi.localIP());
  Serial.println("/");
}

void loop() {
  if (listener < 0) {
    delay(1000);
    return;
  }

  const int client = lwip_accept(listener, nullptr, nullptr);
  if (client < 0) {
    delay(20);
    return;
  }

  // AmebaPro2 lwIP uses integer milliseconds for SO_RCVTIMEO.
  const int timeoutMs = HTTP_TIMEOUT_MS;
  if (lwip_setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &timeoutMs, sizeof(timeoutMs)) == 0) {
    handleRequest(client);
  }
  lwip_close(client);
}
