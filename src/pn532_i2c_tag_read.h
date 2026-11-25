#pragma once

#include <Arduino.h>
#include <driver/gpio.h>

class Pn532I2cTagRead {
public:
    Pn532I2cTagRead(int sda, int scl, uint16_t timeoutMs)
        : sda(static_cast<gpio_num_t>(sda)), scl(static_cast<gpio_num_t>(scl)),
          clockTimeoutUs(static_cast<uint32_t>(timeoutMs) * 1000)
    {
        gpio_set_level(this->sda, 1);
        gpio_set_level(this->scl, 1);
        pinMode(sda, OUTPUT_OPEN_DRAIN);
        pinMode(scl, OUTPUT_OPEN_DRAIN);
    }

    // Zero means no ready frame. A positive result is the complete read size.
    int read(uint8_t address, uint8_t* frame, size_t capacity)
    {
        int size = 0;
        if (!start()) {
            return clockFailed ? PN532_TIMEOUT : 0;
        }
        if (writeAddress(static_cast<uint8_t>((address << 1) | 1))) {
            size = readFrame(frame, capacity);
        }
        stop();
        return clockFailed ? PN532_TIMEOUT : size;
    }

private:
    static constexpr uint8_t halfClockUs = 5;
    const gpio_num_t sda;
    const gpio_num_t scl;
    const uint32_t clockTimeoutUs;
    bool clockFailed = false;

    bool raiseClock()
    {
        gpio_set_level(scl, 1);
        const uint32_t started = micros();
        while (!gpio_get_level(scl)) {
            if (micros() - started >= clockTimeoutUs) {
                clockFailed = true;
                return false;
            }
        }
        delayMicroseconds(halfClockUs);
        return true;
    }

    bool start()
    {
        clockFailed = false;
        gpio_set_level(sda, 1);
        if (!raiseClock() || !gpio_get_level(sda)) {
            return false;
        }
        gpio_set_level(sda, 0);
        delayMicroseconds(halfClockUs);
        gpio_set_level(scl, 0);
        return true;
    }

    void stop()
    {
        gpio_set_level(scl, 0);
        gpio_set_level(sda, 0);
        delayMicroseconds(halfClockUs);
        if (!clockFailed) {
            raiseClock();
        } else {
            gpio_set_level(scl, 1);
        }
        gpio_set_level(sda, 1);
        delayMicroseconds(halfClockUs);
    }

    bool transferBit(bool output)
    {
        if (clockFailed) {
            return true;
        }
        gpio_set_level(sda, output);
        delayMicroseconds(halfClockUs);
        const bool input = raiseClock() && gpio_get_level(sda);
        gpio_set_level(scl, 0);
        return input;
    }

    bool writeAddress(uint8_t byte)
    {
        for (uint8_t mask = 0x80; mask != 0; mask >>= 1) {
            transferBit((byte & mask) != 0);
        }
        return !transferBit(true) && !clockFailed;
    }

    uint8_t readByte()
    {
        uint8_t byte = 0;
        for (uint8_t i = 0; i < 8; ++i) {
            byte = (byte << 1) | transferBit(true);
        }
        return byte;
    }

    int readFrame(uint8_t* frame, size_t capacity)
    {
        frame[0] = readByte();
        const bool ready = (frame[0] & 1) != 0;
        transferBit(!ready);
        if (!ready || clockFailed) {
            return 0;
        }
        for (size_t i = 1; i < 5; ++i) {
            frame[i] = readByte();
            transferBit(false);
        }
        frame[5] = readByte();
        const size_t size = frame[4] + 8;
        const bool validHeader = frame[1] == 0 && frame[2] == 0 && frame[3] == 0xFF &&
            frame[4] >= 2 && static_cast<uint8_t>(frame[4] + frame[5]) == 0;
        transferBit(!validHeader || size > capacity);
        if (!validHeader || size > capacity) {
            return PN532_INVALID_FRAME;
        }
        for (size_t i = 6; i < size; ++i) {
            frame[i] = readByte();
            transferBit(i == size - 1);
        }
        return size;
    }
};
