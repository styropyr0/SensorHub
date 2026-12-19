// Reads a DHT22 that is powered from a pin, so it can be switched off
// between readings on battery projects.

#include <SensorHubDHT.h>
#include <SensorHubUtil.h>
#include <SensorHubProcessing.h>

SensorHubDHT dht(4, SH_DHT22);   // Use SH_DHT11 for a DHT11
SensorHubPower power(5, 2000);   // Supply on pin 5, the DHT22 needs 2 s to wake up
SHTimer interval;

void setup() {
    Serial.begin(115200);
    power.begin();
    dht.begin();
}

void loop() {
    // Every 10 seconds: switch the sensor on.
    if (interval.every(10000)) {
        power.on();
    }

    // Once it has warmed up: read it and switch it off again.
    if (power.ready()) {
        if (dht.read(true)) {
            Serial.print(dht.temperature());
            Serial.print(" C  ");
            Serial.print(dht.humidity());
            Serial.print(" %  dew point ");
            Serial.print(SHUnits::dew_point_c(dht.temperature(), dht.humidity()));
            Serial.println(" C");
        } else {
            Serial.print("Read failed, error ");
            Serial.println(dht.last_error());
        }
        power.off();
    }
}
