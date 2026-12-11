#include <WiFi.h> 
#include <esp_camera.h> 
#include <WiFiUdp.h> 
#include <HTTPClient.h> 
 
const char* ssid = "Sudharsans Laptop"; 
const char* password = "-5232y7B"; 
const char* serverIP = "172.17.8.41"; 
 
const int serverPort = 8080; 
const int feedbackPort = 8081; 
const char* sendIPUrl = "http://%s:5000/%s"; 
 
#define PWDN_GPIO_NUM     32 
#define RESET_GPIO_NUM    -1 
#define XCLK_GPIO_NUM      0 
#define SIOD_GPIO_NUM     26 
#define SIOC_GPIO_NUM     27 
#define Y9_GPIO_NUM       35 
#define Y8_GPIO_NUM       34 
#define Y7_GPIO_NUM       39 
#define Y6_GPIO_NUM       36 
#define Y5_GPIO_NUM       21 
#define Y4_GPIO_NUM       19 
#define Y3_GPIO_NUM       18 
#define Y2_GPIO_NUM        5 
#define VSYNC_GPIO_NUM    25 
#define HREF_GPIO_NUM     23 
#define PCLK_GPIO_NUM     22 
 
#define BUZZER_PIN 2 
 
WiFiUDP udpSend;  
WiFiUDP udpReceive; 
 
bool initCamera(); 
void streamImage(); 
void checkForAIResults(); 
 
#define UDP_PACKET_SIZE 1400 
uint8_t packetBuffer[UDP_PACKET_SIZE]; 
uint8_t receiveBuffer[10];  
 
#define FRAME_START_MARKER 0xAA 
#define FRAME_END_MARKER 0xFF 
 
uint32_t frameCounter = 0; 
 
void connectWifi(){ 
  WiFi.begin(ssid, password); 
  Serial.print("Connecting to WiFi"); 
   
  while (WiFi.status() != WL_CONNECTED) { 
    delay(500); 
    Serial.print("."); 
  } 
  Serial.println(); 
 
  char buffer[100]; 
  sprintf(buffer, sendIPUrl, serverIP, WiFi.localIP().toString().c_str()); 
  Serial.print("URL sent : "); 
  Serial.println(buffer); 
  HTTPClient http; 
  http.begin(buffer); 
  int respCode = http.GET(); 
  if(respCode > 0){ 
    Serial.print("HTTP Response code: "); 
    Serial.println(respCode); 
       
    String payload = http.getString(); 
    Serial.print("Response payload:"); 
    Serial.println(payload); 
  } 
  else{ 
    Serial.print("Error on HTTP request. Error code: "); 
    Serial.println(respCode); 
  } 
  http.end(); 
} 
 
void setup() { 
  Serial.begin(115200); 
  Serial.println(); 
   
  if (!initCamera()) { 
    Serial.println("Camera initialization failed"); 
    return; 
  } 
 
  pinMode(BUZZER_PIN, OUTPUT); 
  digitalWrite(BUZZER_PIN, HIGH);  // Ensure buzzer is off initially 
  delay(2000); 
  digitalWrite(BUZZER_PIN, LOW); 
 
  connectWifi(); 
   
  udpSend.begin(serverPort); 
  udpReceive.begin(feedbackPort); 
   
  Serial.println("Camera streaming started. Listening for AI results on port " + 
String(feedbackPort)); 
} 
 
void loop() { 
  if (WiFi.status() == WL_CONNECTED) { 
    streamImage(); 
     
    checkForAIResults(); 
  } else { 
    Serial.println("WiFi disconnected"); 
    connectWifi(); 
    delay(5000); 
  } 
} 
 
bool initCamera() { 
  camera_config_t config; 
  config.ledc_channel = LEDC_CHANNEL_0; 
  config.ledc_timer = LEDC_TIMER_0; 
  config.pin_d0 = Y2_GPIO_NUM; 
  config.pin_d1 = Y3_GPIO_NUM; 
  config.pin_d2 = Y4_GPIO_NUM; 
  config.pin_d3 = Y5_GPIO_NUM; 
  config.pin_d4 = Y6_GPIO_NUM; 
  config.pin_d5 = Y7_GPIO_NUM; 
  config.pin_d6 = Y8_GPIO_NUM; 
  config.pin_d7 = Y9_GPIO_NUM; 
  config.pin_xclk = XCLK_GPIO_NUM; 
  config.pin_pclk = PCLK_GPIO_NUM; 
  config.pin_vsync = VSYNC_GPIO_NUM; 
  config.pin_href = HREF_GPIO_NUM; 
  config.pin_sscb_sda = SIOD_GPIO_NUM; 
  config.pin_sscb_scl = SIOC_GPIO_NUM; 
  config.pin_pwdn = PWDN_GPIO_NUM; 
  config.pin_reset = RESET_GPIO_NUM; 
  config.xclk_freq_hz = 20000000; 
  config.pixel_format = PIXFORMAT_GRAYSCALE; 
   
  config.frame_size = FRAMESIZE_QVGA; 
  config.fb_count = 2; 
   
  esp_err_t err = esp_camera_init(&config); 
  if (err != ESP_OK) { 
    Serial.printf("Camera init failed with error 0x%x", err); 
    return false; 
  } 
   
  sensor_t* s = esp_camera_sensor_get(); 
  if (s) { 
    s->set_brightness(s, 0); 
    s->set_contrast(s, 1); 
    s->set_gainceiling(s, GAINCEILING_2X); 
    s->set_gain_ctrl(s, 1);  
    s->set_exposure_ctrl(s, 1); 
  } 
   
  return true; 
} 
 
uint32_t min(uint32_t a, uint32_t b){ 
  if(a < b){ 
    return a; 
  } 
  return b; 
} 
 
void streamImage() { 
  camera_fb_t* fb = esp_camera_fb_get(); 
   
  if (!fb) { 
    Serial.println("Camera capture failed"); 
    delay(100); 
    return; 
  } 
   
  frameCounter++; 
   
  uint8_t headerPacket[13]; 
   
  headerPacket[0] = FRAME_START_MARKER; 
  headerPacket[1] = fb->width & 0xFF; 
  headerPacket[2] = (fb->width >> 8) & 0xFF; 
  headerPacket[3] = fb->height & 0xFF; 
  headerPacket[4] = (fb->height >> 8) & 0xFF; 
  headerPacket[5] = fb->len & 0xFF; 
  headerPacket[6] = (fb->len >> 8) & 0xFF; 
  headerPacket[7] = (fb->len >> 16) & 0xFF; 
  headerPacket[8] = (fb->len >> 24) & 0xFF; 
  headerPacket[9] = frameCounter & 0xFF; 
  headerPacket[10] = (frameCounter >> 8) & 0xFF; 
  headerPacket[11] = (frameCounter >> 16) & 0xFF; 
  headerPacket[12] = (frameCounter >> 24) & 0xFF; 
   
  udpSend.beginPacket(serverIP, serverPort); 
  udpSend.write(headerPacket, 13); 
  udpSend.endPacket(); 
   
  delay(1); 
   
  uint32_t totalSent = 0; 
  while (totalSent < fb->len) { 
    uint32_t packetSize = min(UDP_PACKET_SIZE, fb->len - totalSent); 
     
    memcpy(packetBuffer, fb->buf + totalSent, packetSize); 
     
    udpSend.beginPacket(serverIP, serverPort); 
    udpSend.write(packetBuffer, packetSize); 
    udpSend.endPacket(); 
     
    totalSent += packetSize; 
     
    delayMicroseconds(500); 
  } 
   
  uint8_t endPacket = FRAME_END_MARKER; 
  udpSend.beginPacket(serverIP, serverPort); 
  udpSend.write(&endPacket, 1); 
  udpSend.endPacket(); 
   
  esp_camera_fb_return(fb); 
   
  delay(10); 
} 
 
void checkForAIResults() { 
  int packetSize = udpReceive.parsePacket(); 
  if (packetSize) { 
    int len = udpReceive.read(receiveBuffer, 10); 
    if (len > 4) { 
      uint32_t receivedCounter =  
            (uint32_t)receiveBuffer[0] |  
            ((uint32_t)receiveBuffer[1] << 8) |  
            ((uint32_t)receiveBuffer[2] << 16) |  
            ((uint32_t)receiveBuffer[3] << 24); 
             
      uint8_t aiResult = receiveBuffer[4]; 
         
      if (aiResult == 1) { 
        digitalWrite(BUZZER_PIN, HIGH); 
        Serial.println("Buzzer ON"); 
      } else { 
        digitalWrite(BUZZER_PIN, LOW); 
        Serial.println("Buzzer OFF"); 
      } 
    } 
  } 
} 