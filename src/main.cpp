#include <Arduino.h>
#include <PN532.h>
#include <Wire.h>
#include <cstring>

#include "pn532_i2c_diagnostic.h"

namespace {
#if defined(CONFIG_IDF_TARGET_ESP32C3)
constexpr char kBoardName[] = "ESP32-C3";
constexpr char kConsoleName[] = "Native USB";
constexpr int kSdaPin = 5;
constexpr int kSclPin = 6;
#elif defined(CONFIG_IDF_TARGET_ESP32S2)
constexpr char kBoardName[] = "ESP32-S2 Cucumber v1.1";
constexpr char kConsoleName[] = "DEBUG UART0";
constexpr int kSdaPin = 16;
constexpr int kSclPin = 17;
#else
#error Unsupported PN532 diagnostic board
#endif

constexpr uint32_t kClockHz = 100000;
constexpr uint16_t kWireTimeoutMs = 25;
constexpr uint16_t kResponseTimeoutMs = 150;
constexpr uint32_t kPollIntervalMs = 500;
constexpr uint32_t kRecoveryIntervalMs = 2000;
constexpr uint32_t kStatusIntervalMs = 10000;
constexpr uint8_t kEmptyPollsForRemoval = 2;
Pn532I2cDiagnostic reader;
bool busReady = false;
bool readerReady = false;
uint8_t lastUid[10] = {};
uint8_t lastUidLength = 0;
uint8_t emptyPolls = 0;
uint32_t lastStatus = 0;

int16_t exchange(const char* stage, const uint8_t* command, uint8_t commandLength,
                 uint8_t* response, uint8_t responseCapacity)
{
    const int8_t ack = reader.writeCommand(command, commandLength);
    if (ack > 0) {
        Serial.printf("PN532 I2C: %s: command write failed (Wire status %d)\n", stage, ack);
        return -ack;
    }
    if (ack != 0) {
        Serial.printf("PN532 I2C: %s: no valid command ACK (%d)\n", stage, ack);
        return ack;
    }
    if (command[0] == PN532_COMMAND_GETFIRMWAREVERSION) {
        Serial.println("PN532 I2C: GetFirmwareVersion: command ACK");
    }

    const int16_t length = command[0] == PN532_COMMAND_INLISTPASSIVETARGET
        ? reader.readTagPollResponse(response, responseCapacity, kResponseTimeoutMs,
                                     kSdaPin, kSclPin, kClockHz, kWireTimeoutMs)
        : reader.readResponse(response, responseCapacity, kResponseTimeoutMs);
    if (length < 0) {
        Serial.printf("PN532 I2C: %s: missing or invalid response (%d)\n", stage, length);
    }
    return length;
}

bool configure(const char* stage, const uint8_t* command, uint8_t commandLength)
{
    uint8_t response[1] = {};
    const int16_t length = exchange(stage, command, commandLength, response, sizeof(response));
    if (length > 0) {
        Serial.printf("PN532 I2C: %s: unexpected response payload (%d bytes)\n", stage, length);
    }
    return length == 0;
}

bool checkVersion()
{
    if (!busReady) {
        busReady = Wire.begin(kSdaPin, kSclPin, kClockHz);
        if (!busReady) {
            Serial.println("PN532 I2C: Wire initialization failed");
            return false;
        }
        Wire.setTimeOut(kWireTimeoutMs);
        delay(500);
    }

    Wire.beginTransmission(Pn532I2cDiagnostic::address);
    const uint8_t status = Wire.endTransmission();
    if (status != 0) {
        Serial.printf("PN532 I2C: address 0x24: probe failed (Wire status %u)\n",
                      static_cast<unsigned>(status));
        return false;
    }
    Serial.println("PN532 I2C: address 0x24: ACK");

    constexpr uint8_t command[] = {PN532_COMMAND_GETFIRMWAREVERSION};
    uint8_t version[4] = {};
    const int16_t length = exchange("GetFirmwareVersion", command, sizeof(command),
                                    version, sizeof(version));
    if (length < 0) {
        return false;
    }
    if (length != static_cast<int16_t>(sizeof(version)) || version[0] != 0x32) {
        Serial.printf("PN532 I2C: GetFirmwareVersion: invalid version payload (%d bytes)\n", length);
        return false;
    }
    Serial.printf("PN532 I2C: firmware %u.%u (IC 0x%02X)\n",
                  static_cast<unsigned>(version[1]), static_cast<unsigned>(version[2]),
                  static_cast<unsigned>(version[0]));
    return true;
}

bool startReader()
{
    if (!checkVersion()) {
        return false;
    }
    constexpr uint8_t normalMode[] = {PN532_COMMAND_SAMCONFIGURATION, 0x01, 0x00, 0x00};
    // RFConfiguration item 5 sets passive activation to one attempt per poll.
    constexpr uint8_t passiveRetries[] = {PN532_COMMAND_RFCONFIGURATION, 0x05, 0xFF, 0x01, 0x00};
    return configure("SAMConfiguration", normalMode, sizeof(normalMode)) &&
           configure("RFConfiguration", passiveRetries, sizeof(passiveRetries));
}

bool pollTag()
{
    constexpr uint8_t command[] = {PN532_COMMAND_INLISTPASSIVETARGET, 0x01, PN532_MIFARE_ISO14443A};
    constexpr uint8_t uidOffset = 6;
    uint8_t response[64] = {};
    const int16_t length = exchange("InListPassiveTarget", command, sizeof(command),
                                    response, sizeof(response));
    if (length < 0) {
        return false;
    }
    if (length == 1 && response[0] == 0) {
        if (lastUidLength != 0 && ++emptyPolls == kEmptyPollsForRemoval) {
            lastUidLength = 0;
            Serial.println("Tag removed");
        }
        return true;
    }
    const uint8_t uidLength = response[uidOffset - 1];
    if (length < uidOffset || response[0] != 1 || response[1] != 1 ||
        (uidLength != 4 && uidLength != 7 && uidLength != 10) ||
        length < uidOffset + uidLength) {
        Serial.printf("PN532 I2C: invalid tag data (%d bytes)\n", length);
        return false;
    }
    emptyPolls = 0;
    const uint8_t* uid = response + uidOffset;
    if (lastUidLength != uidLength || std::memcmp(lastUid, uid, uidLength) != 0) {
        std::memcpy(lastUid, uid, uidLength);
        lastUidLength = uidLength;
        Serial.print("Tag UID:");
        for (uint8_t i = 0; i < uidLength; ++i) {
            Serial.printf(" %02X", static_cast<unsigned>(uid[i]));
        }
        Serial.println();
    }
    return true;
}
}

void setup()
{
#if defined(CONFIG_IDF_TARGET_ESP32S2)
    Serial.begin(115200, SERIAL_8N1, 44, 43);
#else
    Serial.begin(115200);
#endif
    Serial.printf("%s PN532 I2C diagnostic\n", kBoardName);
    Serial.printf("%s: 115200 baud\n", kConsoleName);
    Serial.printf("PN532 I2C: GPIO%d SDA, GPIO%d SCL, 100 kHz, 7-bit address 0x24\n", kSdaPin, kSclPin);
}

void loop()
{
    if (!readerReady) {
        readerReady = startReader();
        if (!readerReady) {
            delay(kRecoveryIntervalMs);
            return;
        }
        Serial.println("PN532 I2C: polling for ISO14443A tags");
        lastStatus = millis();
    }

    if (!pollTag()) {
        readerReady = false;
        emptyPolls = 0;
        delay(kRecoveryIntervalMs);
        return;
    }

    if (millis() - lastStatus >= kStatusIntervalMs) {
        lastStatus = millis();
        Serial.println(lastUidLength == 0 ? "PN532 I2C: waiting for a tag" : "PN532 I2C: tag present");
    }
    delay(kPollIntervalMs);
}
