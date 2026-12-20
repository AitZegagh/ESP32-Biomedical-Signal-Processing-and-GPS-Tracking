#include <Arduino.h>
#include <Wire.h>
#include "gps.h"
#include <Adafruit_GPS.h>

#define GPS_ADDR 0x10

Adafruit_GPS GPS(&Wire); // select the I2C conctructor
uint32_t LastGPSPrint = 0;
/***************NEED TO BE OUTDOOR AND WAIT AT LEAST 5 MINUTES FOR THE GPS MODULE TO HAVE A FIX CONNECTION****************/

void initGPS()
{
    GPS.begin(GPS_ADDR);
}

void readGPS()
{
    GPS.read();
}

void updateGPS()
{
    if (GPS.newNMEAreceived()) // check wether a complete message has arrived
    {
        char *sentence = GPS.lastNMEA();
        bool success = GPS.parse(sentence);

        if (success == false)
        {
            return;
        }

        if ((millis() - LastGPSPrint) < 2000)
        { // print only every 2 seconds to avoid overloading the terminal
            return;
        }

        LastGPSPrint = millis();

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