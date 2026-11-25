#include <cstring>

#if defined(NFC_INTERFACE_I2C)
#include <PN532.h>
#include "pn532_i2c_diagnostic.h"
#else
#include "pn532_hsu_version.h"
#endif

namespace {
constexpr uint8_t kDebugRxPin = 44;
constexpr uint8_t kDebugTxPin = 43;
constexpr uint16_t kResponseTimeoutMs = 150;
#ifndef CUCUMBER_I2C_EMPTY_POLL_TEST
constexpr uint32_t kRetryIntervalMs = 2000;
constexpr uint32_t kPollIntervalMs = 150;
constexpr uint32_t kStatusIntervalMs = 5000;
constexpr uint8_t kEmptyPollsForRemoval = 2;
#endif

#if defined(NFC_INTERFACE_I2C)
constexpr int kSdaPin = 16;
constexpr int kSclPin = 17;
constexpr uint32_t kClockHz = 100000;
constexpr uint16_t kWireTimeoutMs = 25;
constexpr char kReaderName[] = "PN532 I2C";
Pn532I2cDiagnostic reader;
bool busReady = false;
#else
constexpr uint8_t kReaderRxPin = 16;
constexpr uint8_t kReaderTxPin = 17;
constexpr char kReaderName[] = "PN532 HSU";
PN532_HSU reader(Serial1, kReaderRxPin, kReaderTxPin);
#endif
// Arduino-ESP32 2.x exposes UART0 as Serial with USB CDC on boot disabled.
HardwareSerial& debugConsole = Serial;
#ifndef CUCUMBER_I2C_EMPTY_POLL_TEST
bool readerReady = false;
uint32_t lastStatus = 0;
uint8_t lastUid[10] = {};
uint8_t lastUidLength = 0;
uint8_t emptyPolls = 0;
#endif

int16_t exchange(const char* stage, const uint8_t* command, uint8_t commandLength,
                 uint8_t* response, uint8_t responseCapacity)
{
    const int8_t ack = reader.writeCommand(command, commandLength);
    if (ack > 0) {
        debugConsole.printf("%s: %s: command write failed (Wire status %d)\n", kReaderName, stage, ack);
        return -ack;
    }
    if (ack != 0) {
        debugConsole.printf("%s: %s: no valid command ACK (%d)\n", kReaderName, stage, ack);
        return ack;
    }
#if defined(NFC_INTERFACE_I2C)
    if (command[0] == PN532_COMMAND_GETFIRMWAREVERSION) {
        debugConsole.println("PN532 I2C: GetFirmwareVersion: command ACK");
    }
#endif

#ifdef CUCUMBER_I2C_EMPTY_POLL_TEST
    const int16_t length = command[0] == PN532_COMMAND_INLISTPASSIVETARGET
        ? reader.readEmptyPollResponse(response, kResponseTimeoutMs)
        : reader.readResponse(response, responseCapacity, kResponseTimeoutMs);
#else
    const int16_t length = reader.readResponse(response, responseCapacity, kResponseTimeoutMs);
#endif
    if (length < 0) {
        debugConsole.printf("%s: %s: missing or invalid response (%d)\n", kReaderName, stage, length);
    }
    return length;
}

bool configure(const char* stage, const uint8_t* command, uint8_t commandLength)
{
    uint8_t response[1] = {};
    const int16_t length = exchange(stage, command, commandLength, response, sizeof(response));
    if (length > 0) {
        debugConsole.printf("%s: %s: unexpected response payload (%d bytes)\n", kReaderName, stage, length);
    }
    return length == 0;
}

#if defined(NFC_INTERFACE_I2C)
bool checkVersion()
{
    if (!busReady) {
        busReady = Wire.begin(kSdaPin, kSclPin, kClockHz);
        if (!busReady) {
            debugConsole.println("PN532 I2C: Wire initialization failed");
            return false;
        }
        Wire.setTimeOut(kWireTimeoutMs);
        delay(500);
    }

    Wire.beginTransmission(Pn532I2cDiagnostic::address);
    const uint8_t status = Wire.endTransmission();
    if (status != 0) {
        debugConsole.printf("PN532 I2C: address 0x24: probe failed (Wire status %u)\n",
                            static_cast<unsigned>(status));
        return false;
    }
    debugConsole.println("PN532 I2C: address 0x24: ACK");

    constexpr uint8_t command[] = {PN532_COMMAND_GETFIRMWAREVERSION};
    uint8_t version[4] = {};
    const int16_t length = exchange("GetFirmwareVersion", command, sizeof(command),
                                    version, sizeof(version));
    if (length < 0) {
        return false;
    }
    if (length != static_cast<int16_t>(sizeof(version)) || version[0] != 0x32) {
        debugConsole.printf("PN532 I2C: GetFirmwareVersion: invalid version payload (%d bytes)\n", length);
        return false;
    }
    debugConsole.printf("PN532 I2C: firmware %u.%u (IC 0x%02X)\n",
                        static_cast<unsigned>(version[1]), static_cast<unsigned>(version[2]),
                        static_cast<unsigned>(version[0]));
    return true;
}
#else
bool checkVersion()
{
    debugConsole.println("PN532 HSU: querying GetFirmwareVersion");
    if (!reportPn532Version(reader, debugConsole)) {
        return false;
    }
    debugConsole.println("PN532 HSU: version command ACK and response confirmed");
    return true;
}
#endif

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

#ifdef CUCUMBER_I2C_EMPTY_POLL_TEST
void testEmptyPoll()
{
    constexpr uint8_t command[] = {PN532_COMMAND_INLISTPASSIVETARGET, 0x01, PN532_MIFARE_ISO14443A};
    uint8_t targetCount = 0;
    const uint32_t started = millis();
    const int16_t length = exchange("InListPassiveTarget", command, sizeof(command), &targetCount, 1);
    const auto elapsed = static_cast<unsigned long>(millis() - started);
    if (length == 1 && targetCount == 0) {
        debugConsole.printf("Empty-field test PASS: D5 4B 00, valid checksum (%lu ms)\n", elapsed);
    } else {
        debugConsole.printf("Empty-field test FAIL: result %d, target count %u (%lu ms)\n",
                            length, static_cast<unsigned>(targetCount), elapsed);
    }
}
#else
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
            debugConsole.println("ISO14443A tag removed");
        }
        return true;
    }

    const uint8_t uidLength = response[uidOffset - 1];
    if (response[0] != 1 || (uidLength != 4 && uidLength != 7 && uidLength != 10) ||
        length < uidOffset + uidLength) {
        debugConsole.printf("%s: InListPassiveTarget: invalid target payload (%d bytes)\n", kReaderName, length);
        return false;
    }

    emptyPolls = 0;
    const uint8_t* uid = response + uidOffset;
    if (uidLength != lastUidLength || std::memcmp(uid, lastUid, uidLength) != 0) {
        std::memcpy(lastUid, uid, uidLength);
        lastUidLength = uidLength;
        debugConsole.printf("ISO14443A UID (%u bytes):", static_cast<unsigned>(uidLength));
        for (uint8_t i = 0; i < uidLength; ++i) {
            debugConsole.printf(" %02X", static_cast<unsigned>(uid[i]));
        }
        debugConsole.println();
    }
    return true;
}
#endif
}

void setup()
{
    debugConsole.begin(115200, SERIAL_8N1, kDebugRxPin, kDebugTxPin);
    debugConsole.printf("ESP32-S2 Cucumber v1.1 %s diagnostic\n", kReaderName);
    debugConsole.println("DEBUG UART0: 115200 8N1, no flow control");
#if defined(NFC_INTERFACE_I2C)
    debugConsole.println("PN532 I2C: GPIO16 SDA, GPIO17 SCL, 100 kHz, 7-bit address 0x24");
#ifdef CUCUMBER_I2C_EMPTY_POLL_TEST
    debugConsole.println("Empty-field test starts in 15 seconds. Keep tags out of range.");
    delay(15000);
    debugConsole.println("Starting empty-field test: one tag poll with an 11-byte response read");
    if (startReader()) {
        testEmptyPoll();
    } else {
        debugConsole.println("Empty-field test stopped during reader initialization");
    }
    debugConsole.println("Test finished. Reset to run again.");
#endif
#else
    debugConsole.printf("PN532 UART1: 115200 8N1, no flow control, GPIO%u TX -> RXD, GPIO%u RX <- TXD\n",
                        static_cast<unsigned>(kReaderTxPin), static_cast<unsigned>(kReaderRxPin));
    reader.begin();
#endif
}

void loop()
{
#ifdef CUCUMBER_I2C_EMPTY_POLL_TEST
    delay(1000);
#else
    if (!readerReady) {
        readerReady = startReader();
        if (!readerReady) {
            delay(kRetryIntervalMs);
            return;
        }
        debugConsole.printf("%s: polling for ISO14443A tags\n", kReaderName);
        lastStatus = millis();
    }

    if (!pollTag()) {
        readerReady = false;
        emptyPolls = 0;
        delay(kRetryIntervalMs);
        return;
    }
    if (millis() - lastStatus >= kStatusIntervalMs) {
        lastStatus = millis();
        debugConsole.printf("%s: %s\n", kReaderName, lastUidLength == 0 ? "waiting for a tag" : "tag present");
    }
    delay(kPollIntervalMs);
#endif
}
