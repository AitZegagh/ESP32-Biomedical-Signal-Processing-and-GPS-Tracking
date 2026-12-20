#include <Arduino.h>
#include <Wire.h>
#include "gps.h"
#include <Adafruit_GPS.h>

#define GPS_ADDR 0x10

Adafruit_GPS GPS(&Wire); // select the I2C conctructor

void initGPS()
{
    GPS.begin(GPS_ADDR);
}

void updateGPS()
{
    GPS.read();

    if (GPS.newNMEAreceived()) // check wether a complete message has arrived
    {
        char *sentence = GPS.lastNMEA();
        Serial.println(sentence);
        bool success = GPS.parse(sentence);

        if (success == false)
        {
            return;
        }

        if (GPS.fix)
        { // valid position
            Serial.print("Latitude : ");
            Serial.println(GPS.latitudeDegrees);
            Serial.print("Longitude : ");
            Serial.println(GPS.longitudeDegrees);
        }

        else
        { // unvalid position or not enough data
            Serial.println("waiting for a fix position");
        }
    }
}