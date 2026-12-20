#pragma once

#include <Arduino.h>

namespace finger
{
    void begin();
    bool ReadSample(uint32_t &sample);
    void ProcessSample(uint32_t sample);
    bool HasContact();
}