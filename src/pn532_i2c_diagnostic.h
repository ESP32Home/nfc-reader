#pragma once

#include <Arduino.h>
#include <PN532Interface.h>
#include <Wire.h>
#include <cstring>

#include "pn532_i2c_tag_read.h"

class Pn532I2cDiagnostic {
public:
    static constexpr uint8_t address = 0x24;

    // Positive results are Wire write errors. Negative results are PN532 read errors.
    int8_t writeCommand(const uint8_t* command, uint8_t length)
    {
        uint8_t frame[13];
        if (length == 0 || length > sizeof(frame) - 8) {
            return PN532_INVALID_FRAME;
        }
        commandCode = command[0];
        const uint8_t dataLength = length + 1;
        frame[0] = 0;
        frame[1] = 0;
        frame[2] = 0xFF;
        frame[3] = dataLength;
        frame[4] = -dataLength;
        frame[5] = PN532_HOSTTOPN532;
        uint8_t sum = frame[5];
        for (uint8_t i = 0; i < length; ++i) {
            frame[6 + i] = command[i];
            sum += command[i];
        }
        frame[6 + length] = -sum;
        frame[7 + length] = 0;
        const uint8_t status = write(frame, length + 8);
        if (status != 0) {
            return status;
        }

        constexpr uint8_t ack[] = {0, 0, 0xFF, 0, 0xFF, 0};
        uint8_t received[sizeof(ack) + 1];
        const int8_t result = readReady(received, sizeof(received), millis(), 50);
        if (result != 0) {
            return result;
        }
        return std::memcmp(received + 1, ack, sizeof(ack)) == 0 ? 0 : PN532_INVALID_ACK;
    }

    int16_t readResponse(uint8_t* payload, uint8_t capacity, uint16_t timeout)
    {
        uint8_t frame[74]; // Status, frame overhead and up to 64 payload bytes.
        constexpr size_t prefixSize = 6;
        const uint32_t started = millis();
        int8_t result = readReady(frame, prefixSize, started, timeout);
        if (result != 0) {
            return result;
        }
        const uint8_t length = frame[4];
        const size_t frameSize = length + 8;
        if (!validHeader(frame, length)) {
            return PN532_INVALID_FRAME;
        }
        if (length - 2 > capacity || frameSize > sizeof(frame)) {
            return PN532_NO_SPACE;
        }

        // Wire needs the read size up front. Ask the PN532 to resend after the prefix read.
        constexpr uint8_t nack[] = {0, 0, 0xFF, 0xFF, 0, 0};
        const uint8_t writeStatus = write(nack, sizeof(nack));
        if (writeStatus != 0) {
            return -10 - writeStatus;
        }
        result = readReady(frame, frameSize, started, timeout);
        if (result != 0) {
            return result;
        }
        return decodeResponse(frame, length, payload);
    }

    int16_t readTagPollResponse(uint8_t* payload, uint8_t capacity, uint16_t timeout,
                                int sda, int scl, uint32_t clock, uint16_t wireTimeout)
    {
        // Wire fixes the read size up front. For tag responses, read the length while the bus is open.
        uint8_t frame[74];
        if (!Wire.end()) {
            return PN532_TIMEOUT;
        }
        Pn532I2cTagRead tagBus(sda, scl, wireTimeout);
        const uint32_t started = millis();
        int frameSize = 0;
        do {
            frameSize = tagBus.read(address, frame, sizeof(frame));
            if (frameSize != 0) {
                break;
            }
            delay(2);
        } while (millis() - started < timeout);

        if (!Wire.begin(sda, scl, clock)) {
            return PN532_TIMEOUT;
        }
        Wire.setTimeOut(wireTimeout);
        if (frameSize <= 0) {
            return frameSize == 0 ? PN532_TIMEOUT : frameSize;
        }
        const uint8_t length = frame[4];
        if (length - 2 > capacity) {
            return PN532_NO_SPACE;
        }
        return decodeResponse(frame, length, payload);
    }

private:
    uint8_t commandCode = 0;

    int16_t decodeResponse(const uint8_t* frame, uint8_t length, uint8_t* payload) const
    {
        const size_t frameSize = length + 8;
        if (!validHeader(frame, length) || frame[6] != PN532_PN532TOHOST ||
            frame[7] != static_cast<uint8_t>(commandCode + 1) || frame[frameSize - 1] != 0) {
            return PN532_INVALID_FRAME;
        }
        uint8_t sum = 0;
        for (size_t i = 6; i < frameSize - 1; ++i) {
            sum += frame[i];
        }
        if (sum != 0) {
            return PN532_INVALID_FRAME;
        }
        std::memcpy(payload, frame + 8, length - 2);
        return length - 2;
    }

    static uint8_t write(const uint8_t* frame, size_t size)
    {
        Wire.beginTransmission(address);
        Wire.write(frame, size);
        return Wire.endTransmission();
    }

    static int8_t readReady(uint8_t* frame, size_t size, uint32_t started, uint16_t timeout)
    {
        while (millis() - started < timeout) {
            const size_t received = Wire.requestFrom(address, size, true);
            const int status = received == 0 ? 0 : Wire.read();
            if (status < 0) {
                return PN532_INVALID_FRAME;
            }
            if ((status & 1) != 0) {
                if (received != size) {
                    return PN532_INVALID_FRAME;
                }
                for (size_t i = 1; i < size; ++i) {
                    const int byte = Wire.read();
                    if (byte < 0) {
                        return PN532_INVALID_FRAME;
                    }
                    frame[i] = byte;
                }
                return 0;
            }
            delay(2);
        }
        return PN532_TIMEOUT;
    }

    static bool validHeader(const uint8_t* frame, uint8_t length)
    {
        return frame[1] == 0 && frame[2] == 0 && frame[3] == 0xFF &&
               length >= 2 && frame[4] == length && static_cast<uint8_t>(length + frame[5]) == 0;
    }
};
