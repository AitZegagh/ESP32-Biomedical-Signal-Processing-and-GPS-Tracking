#include <Arduino.h>
#include "verification.h"
#include <heartRate.h>
namespace verification
{
    /****************************************************************************************
     * GLOBAL VARIABLES
     */

    const uint16_t N = 1024;
    const uint8_t fs = 100;
    const uint16_t startup = 300;

    uint32_t count = 0;
    bool beats[N] = {}; // circular buffer
    // in this version we will be using the function checkForBeat(sample) which returns true if a heart
    //  beat was detected and false if not

    /********************************************************************************************
     * HEARTBEAT DETECTION USING SPARKFUN LIBRARY
     */

    void ProcessSample(uint32_t sample, bool contact)
    {
        if (!contact)
        {
            count = 0;
            return;
        }

        beats[count % N] = checkForBeat(sample >> 2); // shift two bits bcoz sparkfun library uses 16 bits
        count++;

        if (count < startup + N)
        {
            return;
        }

        if ((count - startup - N) % fs != 0)
        { // to make sure to calculate bpm only every 100 samples
            return;
        }

        uint16_t first = 0;
        uint16_t last = 0;
        uint16_t total = 0;

        for (uint16_t i = 0; i < N; i++)
        {
            if (beats[(count + i) % N])
            {
                if (total == 0)
                {
                    first = i;
                }
                last = i;
                total++;
            }
        }
        float bpm = 60.0 * fs * (total - 1) / (last - first);
        Serial.print("SparkFun BPM: ");
        Serial.println(bpm);
    }
}
