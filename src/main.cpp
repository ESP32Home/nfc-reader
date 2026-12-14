#include <Arduino.h>
#include <PN532.h>
#include <Preferences.h>
#include <Wire.h>
#include <cstring>

#include "pn532_i2c_diagnostic.h"
#include "uid_display.h"

#ifdef MANTA_BLE
#include "tag_ble.h"
#endif

namespace {
#ifdef MANTA_SUPERMINI
constexpr int kSdaPin = 4;
constexpr int kSclPin = 3;
#else
constexpr int kSdaPin = 0;
constexpr int kSclPin = 1;
#endif
constexpr uint32_t kClockHz = 100000;
constexpr uint16_t kWireTimeoutMs = 25;
constexpr uint16_t kResponseTimeoutMs = 150;
constexpr uint16_t kRecoveryIntervalMs = 2000;
constexpr uint16_t kRemovalDebounceMs = 250;
constexpr uint8_t kJewelPollMode = 0x04;
constexpr char kSettingsNamespace[] = "nfc-reader";
constexpr char kModeKey[] = "scan-mode";
constexpr uint8_t kInvalidMode = 0xFF;

// These values are stored in NVS.
enum class ScanMode : uint8_t { typeA = 0, jewel = 1, mixed = 2 };
constexpr const char* kModeNames[] = {"typea", "jewel", "mixed"};
constexpr size_t kModeCount = sizeof(kModeNames) / sizeof(kModeNames[0]);

struct TagPresence {
    uint8_t uid[10] = {};
    uint8_t uidLength = 0;
    bool removalPending = false;
    uint32_t firstEmptyMs = 0;
};

enum class PollResult { error, empty, present };

Pn532I2cDiagnostic reader;
bool busReady = false;
bool readerReady = false;
bool diagnosticsEnabled = false;
bool readerRetryPending = false;
uint32_t readerRetryStarted = 0;
uint8_t readerVersion[2] = {};
#ifdef MANTA_SUPERMINI
ScanMode scanMode = ScanMode::jewel;
#else
ScanMode scanMode = ScanMode::typeA;
#endif
bool scanModeSaved = false;
TagPresence typeATag;
TagPresence jewelTag;

int16_t exchange(const char* stage, const uint8_t* command, uint8_t commandLength,
                 uint8_t* response, uint8_t responseCapacity)
{
    const int8_t ack = reader.writeCommand(command, commandLength);
    if (ack > 0) {
        if (diagnosticsEnabled) {
            Serial.printf("PN532 I2C: %s: command write failed (Wire status %d)\n", stage, ack);
        }
        return -ack;
    }
    if (ack != 0) {
        if (diagnosticsEnabled) {
            Serial.printf("PN532 I2C: %s: no valid command ACK (%d)\n", stage, ack);
        }
        return ack;
    }
    if (diagnosticsEnabled && command[0] == PN532_COMMAND_GETFIRMWAREVERSION) {
        Serial.println("PN532 I2C: GetFirmwareVersion: command ACK");
    }

    const int16_t length = command[0] == PN532_COMMAND_INLISTPASSIVETARGET
        ? reader.readTagPollResponse(response, responseCapacity, kResponseTimeoutMs,
                                     kSdaPin, kSclPin, kClockHz, kWireTimeoutMs)
        : reader.readResponse(response, responseCapacity, kResponseTimeoutMs);
    if (diagnosticsEnabled && length < 0) {
        Serial.printf("PN532 I2C: %s: missing or invalid response (%d)\n", stage, length);
    }
    return length;
}

bool configure(const char* stage, const uint8_t* command, uint8_t commandLength)
{
    uint8_t response[1] = {};
    const int16_t length = exchange(stage, command, commandLength, response, sizeof(response));
    if (diagnosticsEnabled && length > 0) {
        Serial.printf("PN532 I2C: %s: unexpected response payload (%d bytes)\n", stage, length);
    }
    return length == 0;
}

bool checkVersion()
{
    if (!busReady) {
        busReady = Wire.begin(kSdaPin, kSclPin, kClockHz);
        if (!busReady) {
            if (diagnosticsEnabled) {
                Serial.println("PN532 I2C: Wire initialization failed");
            }
            return false;
        }
        Wire.setTimeOut(kWireTimeoutMs);
        delay(500);
    }

    Wire.beginTransmission(Pn532I2cDiagnostic::address);
    const uint8_t status = Wire.endTransmission();
    if (status != 0) {
        if (diagnosticsEnabled) {
            Serial.printf("PN532 I2C: address 0x24: probe failed (Wire status %u)\n",
                          static_cast<unsigned>(status));
        }
        return false;
    }
    if (diagnosticsEnabled) {
        Serial.println("PN532 I2C: address 0x24: ACK");
    }

    constexpr uint8_t command[] = {PN532_COMMAND_GETFIRMWAREVERSION};
    uint8_t version[4] = {};
    const int16_t length = exchange("GetFirmwareVersion", command, sizeof(command),
                                    version, sizeof(version));
    if (length < 0) {
        return false;
    }
    if (length != static_cast<int16_t>(sizeof(version)) || version[0] != 0x32) {
        if (diagnosticsEnabled) {
            Serial.printf("PN532 I2C: GetFirmwareVersion: invalid version payload (%d bytes)\n", length);
        }
        return false;
    }
    readerVersion[0] = version[1];
    readerVersion[1] = version[2];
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

template <size_t PrefixSize>
void writeTagEvent(const char (&prefix)[PrefixSize], const TagPresence& tag)
{
    constexpr char hex[] = "0123456789ABCDEF";
    constexpr size_t uidStart = PrefixSize - 1;
    char frame[uidStart + 2 * sizeof(tag.uid) + 1];
    const size_t frameLength = uidStart + 2 * tag.uidLength + 1;
    if (!Serial || Serial.availableForWrite() < static_cast<int>(frameLength)) {
        return;
    }
    std::memcpy(frame, prefix, uidStart);
    for (size_t i = 0; i < tag.uidLength; ++i) {
        frame[uidStart + i * 2] = hex[tag.uid[i] >> 4];
        frame[uidStart + i * 2 + 1] = hex[tag.uid[i] & 0x0F];
    }
    frame[frameLength - 1] = '\n';
    Serial.write(frame, frameLength);
}

void publishPresence()
{
#ifdef MANTA_BLE
    publishBlePresence(typeATag.uid, typeATag.uidLength, jewelTag.uid, jewelTag.uidLength);
#endif
}

void clearTag(TagPresence& tag)
{
    if (tag.uidLength != 0) {
        writeTagEvent("@MANTA/1 REMOVED ", tag);
        tag = {};
        publishPresence();
    }
}

PollResult pollTag(uint8_t mode, TagPresence& tag)
{
    const uint8_t command[] = {PN532_COMMAND_INLISTPASSIVETARGET, 0x01, mode};
    const bool jewel = mode == kJewelPollMode;
    const uint8_t uidOffset = jewel ? 4 : 6;
    uint8_t response[64] = {};
    const int16_t length = exchange("InListPassiveTarget", command, sizeof(command),
                                    response, sizeof(response));
    if (length < 0) {
        return PollResult::error;
    }
    if (length == 1 && response[0] == 0) {
        if (tag.uidLength != 0) {
            const uint32_t now = millis();
            if (!tag.removalPending) {
                tag.firstEmptyMs = now;
                tag.removalPending = true;
            }
            if (now - tag.firstEmptyMs >= kRemovalDebounceMs) {
                clearTag(tag);
                if (diagnosticsEnabled) {
                    Serial.println(jewel ? "Jewel tag removed" : "Tag removed");
                }
                const TagPresence& other = jewel ? typeATag : jewelTag;
                if (other.uidLength) {
                    showUid(other.uid, other.uidLength);
                } else {
                    showScanPrompt();
                }
            }
        }
        return PollResult::empty;
    }
    // Jewel returns a four-byte RID directly after SENS_RES, with no UID length byte.
    const uint8_t uidLength = jewel ? 4 : response[uidOffset - 1];
    if (length < uidOffset || response[0] != 1 || response[1] != 1 ||
        (uidLength != 4 && uidLength != 7 && uidLength != 10) ||
        length < uidOffset + uidLength) {
        if (diagnosticsEnabled) {
            Serial.println("PN532 I2C: invalid tag response");
        }
        return PollResult::error;
    }
    tag.removalPending = false;
    const uint8_t* uid = response + uidOffset;
    if (tag.uidLength != uidLength || std::memcmp(tag.uid, uid, uidLength) != 0) {
        std::memcpy(tag.uid, uid, uidLength);
        tag.uidLength = uidLength;
        writeTagEvent("@MANTA/1 TAG ", tag);
        publishPresence();
        if (diagnosticsEnabled) {
            Serial.print(jewel ? "Jewel tag UID:" : "Tag UID:");
            for (uint8_t i = 0; i < uidLength; ++i) {
                Serial.printf(" %02X", static_cast<unsigned>(uid[i]));
            }
            Serial.println();
        }
        showUid(uid, uidLength);
    }
    return PollResult::present;
}

void loadScanMode()
{
    Preferences settings;
    if (settings.begin(kSettingsNamespace, true)) {
        const uint8_t savedMode = settings.getUChar(kModeKey, kInvalidMode);
        if (savedMode < kModeCount) {
            scanMode = static_cast<ScanMode>(savedMode);
            scanModeSaved = true;
        }
    }
}

bool saveScanMode(ScanMode requestedMode)
{
    if (scanModeSaved && requestedMode == scanMode) {
        return true;
    }
    Preferences settings;
    return settings.begin(kSettingsNamespace) &&
           settings.putUChar(kModeKey, static_cast<uint8_t>(requestedMode)) == sizeof(uint8_t);
}

void printStatus()
{
    Serial.printf("OK mode=%s debug=%s reader=%s",
                  kModeNames[static_cast<uint8_t>(scanMode)],
                  diagnosticsEnabled ? "on" : "off",
                  readerReady ? "ready" : "retrying");
    if (readerReady) {
        Serial.printf(" firmware=%u.%u", static_cast<unsigned>(readerVersion[0]),
                      static_cast<unsigned>(readerVersion[1]));
    }
    Serial.println();
}

void handleCommand(const char* line)
{
    if (std::strcmp(line, "debug") == 0 || std::strcmp(line, "diagnose") == 0 ||
        std::strcmp(line, "debug on") == 0) {
        diagnosticsEnabled = true;
        printStatus();
        return;
    }
    if (std::strcmp(line, "debug off") == 0) {
        diagnosticsEnabled = false;
        printStatus();
        return;
    }
    if (std::strcmp(line, "mode") == 0 || std::strcmp(line, "status") == 0) {
        printStatus();
        return;
    }
    if (std::strncmp(line, "mode ", 5) == 0) {
        for (uint8_t mode = 0; mode < kModeCount; ++mode) {
            if (std::strcmp(line + 5, kModeNames[mode]) != 0) {
                continue;
            }
            const auto requestedMode = static_cast<ScanMode>(mode);
            if (!saveScanMode(requestedMode)) {
                Serial.println("ERR could not save mode");
                return;
            }
            if (requestedMode != scanMode) {
                clearTag(typeATag);
                clearTag(jewelTag);
                scanMode = requestedMode;
                showScanPrompt();
            }
            scanModeSaved = true;
            printStatus();
            return;
        }
    }
    Serial.println("ERR use mode [typea|jewel|mixed], status, debug [on|off], or diagnose");
}

void serviceSerial()
{
    static char line[32];
    static size_t length = 0;
    static bool invalid = false;

    // Bound the USB work per cycle so continuous input cannot starve the reader.
    for (size_t bytes = 0; bytes < sizeof(line); ++bytes) {
        const int byte = Serial.read();
        if (byte < 0) {
            return;
        }
        if (byte == '\n' || byte == '\r') {
            if (invalid) {
                Serial.println("ERR invalid command line");
            } else if (length != 0) {
                line[length] = '\0';
                handleCommand(line);
            }
            length = 0;
            invalid = false;
        } else if (byte < ' ' || byte > '~' || length == sizeof(line) - 1) {
            invalid = true;
        } else if (!invalid) {
            line[length++] = static_cast<char>(byte);
        }
    }
}

void scheduleReaderRetry()
{
    readerReady = false;
    readerRetryPending = true;
    readerRetryStarted = millis();
    typeATag.removalPending = false;
    jewelTag.removalPending = false;
}
}

void setup()
{
    Serial.begin(115200);
    Serial.setTxTimeoutMs(1);
    loadScanMode();
#ifdef MANTA_BLE
    startTagBle();
#endif
    startDisplay();
}

void loop()
{
    serviceSerial();
    if (!readerReady) {
        if (readerRetryPending && millis() - readerRetryStarted < kRecoveryIntervalMs) {
            delay(1);
            return;
        }
        readerReady = startReader();
        if (!readerReady) {
            scheduleReaderRetry();
            return;
        }
        readerRetryPending = false;
        if (diagnosticsEnabled) {
            printStatus();
        }
    }

    PollResult result = PollResult::empty;
    if (scanMode != ScanMode::jewel) {
        result = pollTag(PN532_MIFARE_ISO14443A, typeATag);
    }
    if (scanMode != ScanMode::typeA && result == PollResult::empty) {
        result = pollTag(kJewelPollMode, jewelTag);
    }
    if (result == PollResult::error) {
        scheduleReaderRetry();
    }
}
