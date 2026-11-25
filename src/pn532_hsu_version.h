#pragma once

#include <Arduino.h>
#include <PN532.h>
#include <PN532_HSU.h>

inline bool reportPn532Version(PN532_HSU& reader, Print& console)
{
    reader.wakeup();
    delay(10);
    constexpr uint8_t command = PN532_COMMAND_GETFIRMWAREVERSION;
    const int8_t ack = reader.writeCommand(&command, 1);
    if (ack != 0) {
        console.printf("PN532 HSU: no valid command ACK (%d)\n", ack);
        return false;
    }

    constexpr uint16_t responseTimeoutMs = 100;
    uint8_t version[4] = {};
    const int16_t length = reader.readResponse(version, sizeof(version), responseTimeoutMs);
    if (length != static_cast<int16_t>(sizeof(version)) || version[0] != 0x32) {
        console.printf("PN532 HSU: command ACK, invalid or missing version response (%d)\n", length);
        return false;
    }

    console.printf("PN532 HSU: firmware %u.%u (IC 0x%02X)\n",
                   static_cast<unsigned>(version[1]), static_cast<unsigned>(version[2]),
                   static_cast<unsigned>(version[0]));
    return true;
}
