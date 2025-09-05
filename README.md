# PCM9211 Arduino Library

Arduino library for controlling the **Texas Instruments PCM9211** digital audio transceiver via I²C.

This library supports initializing the PCM9211, configuring input/output routing, selecting ADC modes, and handling errors.

---

## Features

- Simple initialization with sample rate and format
- Configure ADC modes and thresholds
- Flexible input/output multiplexer control
- Error monitoring support

---

## Installation

1. Clone or download this repository.
2. Copy it into your Arduino `libraries/` folder.
3. Restart the Arduino IDE.

---

## Dependencies

This library requires the following dependencies:

```cpp
#include <ArduinoLog.h>
#include <Adafruit_I2CDevice.h>
````

You can install them directly from the Arduino Library Manager.

---

## Usage Example

```cpp
#include <ArduinoLog.h>
#include <PCM9211.h>
#include <Wire.h>

PCM9211 pcm92xx(ADR_PCM9211, &Wire, PCM_RST_PIN, PCM_ERR_PIN);

void setup() {
  Serial.begin(115200);
  Log.begin(LOG_LEVEL_VERBOSE, &Serial);

  Serial.println(F("Initializing PCM9211..."));
  if (!pcm92xx.begin(48000, PCM9211_FMT_I2S)) {
    Serial.println(F("PCM9211 not Initialized!"));
    while (1);
  }

  // Configure ADC
  pcm92xx.adcMode(PCM9211_ADC_SLAVE, PCM9211_ADC_THR_OFF);

  // Route outputs
  pcm92xx.setOutputMux(PCM9211_MAIN_OUT_MUX, PCM9211_MUX_SRC_ADC);
  pcm92xx.setOutputMux(PCM9211_AUX_OUT_MUX, PCM9211_MUX_SRC_ADC);
}

void loop() {
  // Your application loop
}
```

---

## Short-API Overview

* `begin(sampleRate, format)`
* `adcMode(uint8_t mode, uint8_t threshold)`
* `setOutputMux(uint8_t output, uint8_t source)`

---
