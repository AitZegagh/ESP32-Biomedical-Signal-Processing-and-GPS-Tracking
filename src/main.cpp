#include <Arduino.h>
#include "finger.h"
#include "verification.h"

namespace PPG = finger;
const bool verificationMode = true;

void setup()
{
  Serial.begin(115200);
  PPG::begin();
}

void loop()
{
  uint32_t sample;
  if (PPG::ReadSample(sample))
  {

    PPG::ProcessSample(sample);

    if (verificationMode)
    {
      verification::ProcessSample(sample, PPG::HasContact());
    }
  }
}