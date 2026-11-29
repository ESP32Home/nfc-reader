#include <Arduino.h>
#include <PN532.h>
#include <Wire.h>
#include <cstring>

#include "pn532_i2c_diagnostic.h"
#if defined(CONFIG_IDF_TARGET_ESP32C3)
#include "uid_display.h"
#endif

namespace {
#if defined(CONFIG_IDF_TARGET_ESP32C3)
constexpr char kBoardName[] = "ESP32-C3";
constexpr char kConsoleName[] = "Native USB";
constexpr int kSdaPin = 0;
constexpr int kSclPin = 1;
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
constexpr uint32_t kRecoveryIntervalMs = 2000;
constexpr uint8_t kJewelPollMode = 0x04;
#if defined(NFC_PHONE_PROFILE)
constexpr bool kDiagnosticConsole = false;
#else
constexpr bool kDiagnosticConsole = true;
#endif

enum class ScanMode { typeA, jewel, mixed };

struct ScanConfig {
    ScanMode mode;
    uint32_t intervalMs; // Zero starts the next scan as soon as the current one finishes.
    uint32_t removalDebounceMs;
};

// Built-in defaults, also used for bring-up before persistent settings exist.
constexpr ScanConfig kDefaultScanConfig{ScanMode::jewel, 0, 250};
#if defined(NFC_PHONE_PROFILE)
static_assert(kDefaultScanConfig.mode == ScanMode::jewel, "Phone profile requires Jewel polling");
#endif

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
bool startupComplete = false;
TagPresence typeATag;
TagPresence jewelTag;

int16_t exchange(const char* stage, const uint8_t* command, uint8_t commandLength,
                 uint8_t* response, uint8_t responseCapacity)
{
    const int8_t ack = reader.writeCommand(command, commandLength);
    if (ack > 0) {
        if (kDiagnosticConsole && !startupComplete) {
            Serial.printf("PN532 I2C: %s: command write failed (Wire status %d)\n", stage, ack);
        }
        return -ack;
    }
    if (ack != 0) {
        if (kDiagnosticConsole && !startupComplete) {
            Serial.printf("PN532 I2C: %s: no valid command ACK (%d)\n", stage, ack);
        }
        return ack;
    }
    if (kDiagnosticConsole && !startupComplete && command[0] == PN532_COMMAND_GETFIRMWAREVERSION) {
        Serial.println("PN532 I2C: GetFirmwareVersion: command ACK");
    }

    const int16_t length = command[0] == PN532_COMMAND_INLISTPASSIVETARGET
        ? reader.readTagPollResponse(response, responseCapacity, kResponseTimeoutMs,
                                     kSdaPin, kSclPin, kClockHz, kWireTimeoutMs)
        : reader.readResponse(response, responseCapacity, kResponseTimeoutMs);
    if (kDiagnosticConsole && !startupComplete && length < 0) {
        Serial.printf("PN532 I2C: %s: missing or invalid response (%d)\n", stage, length);
    }
    return length;
}

bool configure(const char* stage, const uint8_t* command, uint8_t commandLength)
{
    uint8_t response[1] = {};
    const int16_t length = exchange(stage, command, commandLength, response, sizeof(response));
    if (kDiagnosticConsole && !startupComplete && length > 0) {
        Serial.printf("PN532 I2C: %s: unexpected response payload (%d bytes)\n", stage, length);
    }
    return length == 0;
}

bool checkVersion()
{
    if (!busReady) {
        busReady = Wire.begin(kSdaPin, kSclPin, kClockHz);
        if (!busReady) {
            if (kDiagnosticConsole && !startupComplete) {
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
        if (kDiagnosticConsole && !startupComplete) {
            Serial.printf("PN532 I2C: address 0x24: probe failed (Wire status %u)\n",
                          static_cast<unsigned>(status));
        }
        return false;
    }
    if (kDiagnosticConsole && !startupComplete) {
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
        if (kDiagnosticConsole && !startupComplete) {
            Serial.printf("PN532 I2C: GetFirmwareVersion: invalid version payload (%d bytes)\n", length);
        }
        return false;
    }
    if (kDiagnosticConsole && !startupComplete) {
        Serial.printf("PN532 I2C: firmware %u.%u (IC 0x%02X)\n",
                      static_cast<unsigned>(version[1]), static_cast<unsigned>(version[2]),
                      static_cast<unsigned>(version[0]));
    }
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

#if defined(NFC_PHONE_PROFILE)
template <size_t PrefixSize>
void writeJewelEvent(const char (&prefix)[PrefixSize], const uint8_t* uid)
{
    constexpr char hex[] = "0123456789ABCDEF";
    constexpr size_t uidStart = PrefixSize - 1;
    char frame[uidStart + 8 + 1];
    if (!Serial || Serial.availableForWrite() < static_cast<int>(sizeof(frame))) {
        return;
    }
    std::memcpy(frame, prefix, uidStart);
    for (size_t i = 0; i < 4; ++i) {
        frame[uidStart + i * 2] = hex[uid[i] >> 4];
        frame[uidStart + i * 2 + 1] = hex[uid[i] & 0x0F];
    }
    frame[sizeof(frame) - 1] = '\n';
    Serial.write(frame, sizeof(frame));
}
#endif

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
            if (now - tag.firstEmptyMs >= kDefaultScanConfig.removalDebounceMs) {
#if defined(NFC_PHONE_PROFILE)
                writeJewelEvent("@MANTA/1 REMOVED ", tag.uid);
#endif
                tag.uidLength = 0;
                tag.removalPending = false;
                if (kDiagnosticConsole) {
                    Serial.println(jewel ? "Jewel tag removed" : "Tag removed");
                }
#if defined(CONFIG_IDF_TARGET_ESP32C3)
                const TagPresence& other = jewel ? typeATag : jewelTag;
                if (other.uidLength) {
                    showUid(other.uid, other.uidLength);
                } else {
                    showScanPrompt();
                }
#endif
            }
        }
        return PollResult::empty;
    }
    // Jewel returns a four-byte RID directly after SENS_RES, with no UID length byte.
    const uint8_t uidLength = jewel ? 4 : response[uidOffset - 1];
    if (length < uidOffset || response[0] != 1 || response[1] != 1 ||
        (uidLength != 4 && uidLength != 7 && uidLength != 10) ||
        length < uidOffset + uidLength) {
        return PollResult::error;
    }
    tag.removalPending = false;
    const uint8_t* uid = response + uidOffset;
    if (tag.uidLength != uidLength || std::memcmp(tag.uid, uid, uidLength) != 0) {
        std::memcpy(tag.uid, uid, uidLength);
        tag.uidLength = uidLength;
#if defined(NFC_PHONE_PROFILE)
        writeJewelEvent("@MANTA/1 TAG ", uid);
#else
        Serial.print(jewel ? "Jewel tag UID:" : "Tag UID:");
        for (uint8_t i = 0; i < uidLength; ++i) {
            Serial.printf(" %02X", static_cast<unsigned>(uid[i]));
        }
        Serial.println();
#endif
#if defined(CONFIG_IDF_TARGET_ESP32C3)
        showUid(uid, uidLength);
#endif
    }
    return PollResult::present;
}
}

void setup()
{
#if defined(CONFIG_IDF_TARGET_ESP32S2)
    Serial.begin(115200, SERIAL_8N1, 44, 43);
#else
    Serial.begin(115200);
#if defined(NFC_PHONE_PROFILE)
    Serial.setTxTimeoutMs(1);
#endif
    uidDisplay.begin();
    showScanPrompt();
#endif
    if (kDiagnosticConsole) {
        Serial.printf("%s PN532 I2C diagnostic\n", kBoardName);
        Serial.printf("%s: 115200 baud\n", kConsoleName);
        Serial.printf("PN532 I2C: GPIO%d SDA, GPIO%d SCL, 100 kHz, 7-bit address 0x24\n", kSdaPin, kSclPin);
    }
}

void loop()
{
    if (!readerReady) {
        readerReady = startReader();
        if (!readerReady) {
            delay(kRecoveryIntervalMs);
            return;
        }
        if (kDiagnosticConsole && !startupComplete) {
            const char* mode = kDefaultScanConfig.mode == ScanMode::jewel ? "Jewel/Topaz only" :
                               kDefaultScanConfig.mode == ScanMode::typeA ? "ISO14443A only" :
                               "ISO14443A and Jewel/Topaz";
            if (kDefaultScanConfig.intervalMs == 0) {
                Serial.printf("PN532 I2C: polling %s back-to-back\n", mode);
            } else {
                Serial.printf("PN532 I2C: polling %s every %lu ms\n",
                              mode, static_cast<unsigned long>(kDefaultScanConfig.intervalMs));
            }
            Serial.printf("PN532 I2C: removal debounce %lu ms\n",
                          static_cast<unsigned long>(kDefaultScanConfig.removalDebounceMs));
            startupComplete = true;
        }
    }

    const uint32_t started = millis();
    PollResult result = PollResult::empty;
    if (kDefaultScanConfig.mode != ScanMode::jewel) {
        result = pollTag(PN532_MIFARE_ISO14443A, typeATag);
    }
    if (kDefaultScanConfig.mode != ScanMode::typeA && result == PollResult::empty) {
        result = pollTag(kJewelPollMode, jewelTag);
    }
    if (result == PollResult::error) {
        readerReady = false;
        typeATag.removalPending = false;
        jewelTag.removalPending = false;
        delay(kRecoveryIntervalMs);
        return;
    }

    const uint32_t elapsed = millis() - started;
    if (elapsed < kDefaultScanConfig.intervalMs) {
        delay(kDefaultScanConfig.intervalMs - elapsed);
    }
}
