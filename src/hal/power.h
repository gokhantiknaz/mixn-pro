#pragma once
#include <stdint.h>

// Pil izleme: ONX3248G035'in LiPo ADC hatti (GPIO4, ADC1_CH3), bolucu
// 1.05M / 2.15M (vendor 08_battery_test). Sarj durumu PCF8574 P2 (CHG_N).
namespace hal {

void powerInit();

uint16_t batteryMillivolts();  // pil ucundaki gerilim (bolucu telafi edilmis)
uint8_t batteryPercent();      // 1S LiPo egrisi
bool batteryValid();           // olcum makul mu
bool batteryLow();             // valid && < %15
bool batteryCharging();        // sarj entegresi sarj ediyor mu

}  // namespace hal
