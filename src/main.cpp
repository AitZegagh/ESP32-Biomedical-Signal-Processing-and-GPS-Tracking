#include <Arduino.h>
#include "finger.h"
#include "verification.h"
#include "gps.h"

namespace PPG = finger;
const bool verificationMode = true;
const bool GPSon = true;
void setup()
{
  Serial.begin(115200);
  PPG::begin();

  if (GPSon)
  {
    initGPS();
  }
}

void loop()
{

  if (GPSon)
  {
    updateGPS();
  }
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