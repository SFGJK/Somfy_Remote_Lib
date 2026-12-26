#include <Arduino.h>
#include <EEPROM.h>
#include <EEPROMRollingCodeStorage.h>
#include <SomfyRemote.h>
#include <ELECHOUSE_CC1101_SRC_DRV.h>
#include <ESP8266WiFi.h>
#include <WiFiUdp.h>
#include <PubSubClient.h>

#define CC1101_FREQUENCY 433.42

// WiFi credentials
const char* ssid = "KSN2";
const char* password = "donot02meshup20withus21";

// MQTT Broker
const char* mqtt_server = "192.168.6.12"; // Replace with your MQTT broker address
const int mqttPort = 1884;
const char* mqttUser = "MQTTiob";
const char* mqttPassword = "MQTTiob2023";
const char* mqttTopicSomfy = "ESP2Somfy";


#ifdef ESP32
#define EMITTER_GPIO 2  // for esp32! Transmit on GPIO pin 2.
#define COLLECTOR_GPIO 4 // GPIO pin 4
#elif ESP8266
#define EMITTER_GPIO 5  // for esp8266! Transmit on pin 5 = D1
#define COLLECTOR_GPIO 4 // pin 4 = D2
#else
#define EMITTER_GPIO 6  // for Arduino! Transmit on pin 6.
#define COLLECTOR_GPIO 0 // Receiver on interrpt 0 => that is pin #2
#endif


// Define 22 remote addresses
const uint32_t remoteAddresses[] = {
    0x65dc00, 0x25b5d5, 0xc6c78f, 0x59714b, 0x1a2b3c, 0x4d5e6f, 0x7f8e9d, 0xaa1b2c, 
    0xcc3d4e, 0xee5f6d, 0xff7a8b, 0x112233, 0x445566, 0x778899, 0x99aabb, 0xbccdde, 
    0xddeeff, 0x123456, 0x789abc, 0xdef012, 0x345678, 0x9abcdef
};

// Create arrays to hold the rolling code storages and remote objects
EEPROMRollingCodeStorage rollingCodeStorages[22] = {
    EEPROMRollingCodeStorage(0), EEPROMRollingCodeStorage(2), EEPROMRollingCodeStorage(4), EEPROMRollingCodeStorage(6),
    EEPROMRollingCodeStorage(8), EEPROMRollingCodeStorage(10), EEPROMRollingCodeStorage(12), EEPROMRollingCodeStorage(14),
    EEPROMRollingCodeStorage(16), EEPROMRollingCodeStorage(18), EEPROMRollingCodeStorage(20), EEPROMRollingCodeStorage(22),
    EEPROMRollingCodeStorage(24), EEPROMRollingCodeStorage(26), EEPROMRollingCodeStorage(28), EEPROMRollingCodeStorage(30),
    EEPROMRollingCodeStorage(32), EEPROMRollingCodeStorage(34), EEPROMRollingCodeStorage(36), EEPROMRollingCodeStorage(38),
    EEPROMRollingCodeStorage(40), EEPROMRollingCodeStorage(42)
};

SomfyRemote somfyRemotes[22] = {
    SomfyRemote(EMITTER_GPIO, remoteAddresses[0], &rollingCodeStorages[0]), SomfyRemote(EMITTER_GPIO, remoteAddresses[1], &rollingCodeStorages[1]),
    SomfyRemote(EMITTER_GPIO, remoteAddresses[2], &rollingCodeStorages[2]), SomfyRemote(EMITTER_GPIO, remoteAddresses[3], &rollingCodeStorages[3]),
    SomfyRemote(EMITTER_GPIO, remoteAddresses[4], &rollingCodeStorages[4]), SomfyRemote(EMITTER_GPIO, remoteAddresses[5], &rollingCodeStorages[5]),
    SomfyRemote(EMITTER_GPIO, remoteAddresses[6], &rollingCodeStorages[6]), SomfyRemote(EMITTER_GPIO, remoteAddresses[7], &rollingCodeStorages[7]),
    SomfyRemote(EMITTER_GPIO, remoteAddresses[8], &rollingCodeStorages[8]), SomfyRemote(EMITTER_GPIO, remoteAddresses[9], &rollingCodeStorages[9]),
    SomfyRemote(EMITTER_GPIO, remoteAddresses[10], &rollingCodeStorages[10]), SomfyRemote(EMITTER_GPIO, remoteAddresses[11], &rollingCodeStorages[11]),
    SomfyRemote(EMITTER_GPIO, remoteAddresses[12], &rollingCodeStorages[12]), SomfyRemote(EMITTER_GPIO, remoteAddresses[13], &rollingCodeStorages[13]),
    SomfyRemote(EMITTER_GPIO, remoteAddresses[14], &rollingCodeStorages[14]), SomfyRemote(EMITTER_GPIO, remoteAddresses[15], &rollingCodeStorages[15]),
    SomfyRemote(EMITTER_GPIO, remoteAddresses[16], &rollingCodeStorages[16]), SomfyRemote(EMITTER_GPIO, remoteAddresses[17], &rollingCodeStorages[17]),
    SomfyRemote(EMITTER_GPIO, remoteAddresses[18], &rollingCodeStorages[18]), SomfyRemote(EMITTER_GPIO, remoteAddresses[19], &rollingCodeStorages[19]),
    SomfyRemote(EMITTER_GPIO, remoteAddresses[20], &rollingCodeStorages[20]), SomfyRemote(EMITTER_GPIO, remoteAddresses[21], &rollingCodeStorages[21])
};

// WiFi and MQTT clients
WiFiClient espClient;
PubSubClient mqttClient(espClient);

void setup_wifi() {
    delay(10);
    Serial.println();
    Serial.print("Connecting to ");
    Serial.println(ssid);

    WiFi.begin(ssid, password);

    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }

    Serial.println("");
    Serial.println("WiFi connected");
    Serial.println("IP address: ");
    Serial.println(WiFi.localIP());
}

void sendCommandToRemote(int remoteIndex, Command command) {
    if (remoteIndex >= 0 && remoteIndex < 22) {
        ELECHOUSE_cc1101.SetTx(); 
        somfyRemotes[remoteIndex].sendCommand(command);
        ELECHOUSE_cc1101.setSidle();
    } else {
        Serial.println("Unknown remote index: " + String(remoteIndex));
    }
}

void processInput(const String& inputString) {
    int separatorIndex = inputString.indexOf('_');
    
    if (separatorIndex > 0) {
        String remotesStr = inputString.substring(0, separatorIndex);
        String commandStr = inputString.substring(separatorIndex + 1);
        Command command = getSomfyCommand(commandStr);

        int startIndex = 0;
        int endIndex = remotesStr.indexOf(',');
        while (endIndex != -1) {
            String remoteStr = remotesStr.substring(startIndex, endIndex);
            int remoteIndex = remoteStr.toInt() - 1; // Extract the remote number and convert to index
            sendCommandToRemote(remoteIndex, command);
            startIndex = endIndex + 1;
            endIndex = remotesStr.indexOf(',', startIndex);
        }
        // Send command to the last (or only) remote in the list
        String remoteStr = remotesStr.substring(startIndex);
        int remoteIndex = remoteStr.toInt() - 1;
        sendCommandToRemote(remoteIndex, command);
    } else {
        Serial.println("Invalid command format");
    }
}


void callback(char* topic, byte* payload, unsigned int length) {
    String message;
    for (unsigned int i = 0; i < length; i++) {
        message += (char)payload[i];
    }
    message.trim();
    processInput(message);
}

void reconnect() {
    while (!mqttClient.connected()) {
        Serial.print("Attempting MQTT connection...");
        if (mqttClient.connect("ESP8266Client", mqttUser, mqttPassword)) {
            Serial.println("connected");
            mqttClient.subscribe("somfy/commands");
        } else {
            Serial.print("failed, rc=");
            Serial.print(mqttClient.state());
            Serial.println(" try again in 5 seconds");
            delay(5000);
        }
    }
}

void setup() {
    Serial.begin(115200);
    pinMode(EMITTER_GPIO, OUTPUT);
    digitalWrite(EMITTER_GPIO, LOW);
    ELECHOUSE_cc1101.Init();
	ELECHOUSE_cc1101.setMHZ(CC1101_FREQUENCY);

    
#if defined(ESP32)
    if (!EEPROM.begin(44)) { // Adjust size as needed
        Serial.println("failed to initialise EEPROM");
        delay(1000);
    }
#elif defined(ESP8266)
    EEPROM.begin(44); // Adjust size as needed
#endif

    setup_wifi();
    mqttClient.setServer(mqtt_server, mqttPort);
    mqttClient.setCallback(callback);
    Serial.println("[SETUP] Setup completed!");
    Serial.println("[HELP - HOWTO] ... ");
    Serial.println("[Projekt] Somfy_Remote_Lib' ");
}


void loop() {
    if (!mqttClient.connected()) {
        reconnect();
    }
    mqttClient.loop();

    if (Serial.available() > 0) {
        String inputString = Serial.readStringUntil('\n');
        inputString.trim();  // Remove any leading or trailing whitespace
        processInput(inputString);
    }
}
