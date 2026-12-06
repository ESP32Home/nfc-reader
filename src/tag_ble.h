#pragma once

#include <cstdint>

void startTagBle();
void publishBlePresence(const uint8_t* typeA, uint8_t typeALength,
                        const uint8_t* jewel, uint8_t jewelLength);
