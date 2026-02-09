# ESP32 Thermostat - Wiring Guide

## Component List

### Main Components
- ESP32 Dev Board (30-pin or 38-pin)
- 0.96" OLED Display (SSD1306, 128x64, I2C)
- 3x Momentary Push Buttons (tactile switches)
- DS18B20 Temperature Sensor
- DHT22 Humidity/Temperature Sensor
- Relay for Heater Control
- NPN Transistors (2N2222 or similar) for Fan and Pump control

### Additional Components
- Resistors:
  - 4.7kΩ (for DS18B20 pull-up)
  - 10kΩ (for DHT22 pull-up)
  - 220Ω (for status LED)
  - 1kΩ (for fan PWM circuit)
  - 10kΩ (for fan pull-up)
  - 100kΩ (for fan RC filter)
  - Various resistors for pump PWM circuit
- Capacitors:
  - 10µF (for fan RC filter)
- LED (for status indicator)
- Breadboard and jumper wires

---

## Wiring Diagram

### OLED Display (SSD1306 I2C)

```
OLED Pin    →  ESP32 Pin
─────────────────────────
VCC         →  3.3V
GND         →  GND
SCL         →  GPIO22 (I2C Clock)
SDA         →  GPIO21 (I2C Data)
```

**Notes:**
- Most OLED breakout boards have onboard pull-up resistors for I2C
- If your OLED supports 5V, you can use 5V, but 3.3V is safer for ESP32
- Default I2C address is 0x3C (configured in code)

---

### Buttons (UP, DOWN, MODE)

```
Button UP:
  One side  →  GPIO19
  Other side → GND
  (Internal pull-up resistor enabled in code)

Button DOWN:
  One side  →  GPIO23
  Other side → GND
  (Internal pull-up resistor enabled in code)

Button MODE:
  One side  →  GPIO25
  Other side → GND
  (Internal pull-up resistor enabled in code)
```

**Button Functions:**
- **UP:** Increase target temperature by 0.5°C (short press)
- **DOWN:** Decrease target temperature by 0.5°C (short press)
- **MODE:** Cycle through modes: OFF → HEAT → COOL → FAN → OFF (short press)
- **MODE (long press):** Cycle fan modes: QUIET → NORMAL → BLAST (when in COOL or FAN mode)

**Notes:**
- Use standard momentary tactile switches (normally open)
- No external pull-up resistors needed (ESP32 internal pull-ups are enabled)
- Debouncing is handled in software (50ms debounce time)

---

### Temperature Sensor (DS18B20)

```
DS18B20 Pin →  Connection
──────────────────────────
VCC (Red)   →  3.3V
GND (Black) →  GND
Data (Yellow)→ GPIO5 + 4.7kΩ pull-up to 3.3V
```

**Notes:**
- 4.7kΩ pull-up resistor required on data line
- Supports multiple sensors on same bus (1-Wire protocol)
- Can use parasitic power mode with stronger pull-up (not recommended)

---

### Humidity Sensor (DHT22)

```
DHT22 Pin   →  Connection
──────────────────────────
VCC (Pin 1) →  3.3V or 5V
Data (Pin 2)→  GPIO18 + 10kΩ pull-up to VCC
NC (Pin 3)  →  Not connected
GND (Pin 4) →  GND
```

**Notes:**
- 10kΩ pull-up resistor recommended on data line (some breakout boards include this)
- DHT22 can run on 3.3V or 5V
- If using 4-pin module, it may only have 3 pins (VCC, Data, GND)

---

### Heater Control Relay

```
ESP32 GPIO2 → Relay Input (or via transistor/driver)
Relay COM   → Heater Power (AC line)
Relay NO    → Heater Load
```

**Notes:**
- Use proper AC-rated relay for heater control
- Consider using solid-state relay (SSR) for silent operation
- Ensure proper isolation between ESP32 and AC mains

---

### Fan PWM Control (via NPN Transistor)

```
Circuit: GPIO17 → 1kΩ → 10µF → 100kΩ → Base (2N2222)
         Collector (2N2222) → 10kΩ pull-up → Wall FAN signal
         Collector (2N2222) → Wall FAN control
         Emitter (2N2222) → GND
```

**Notes:**
- RC filter (10µF + 100kΩ) smooths PWM signal
- 10kΩ pull-up maintains proper idle voltage for wall circuit
- Higher PWM = more pull-down = lower FAN voltage = HIGHER fan speed
- PWM range: 0 (fan off), 53 (10% min speed), 62 (100% max speed)

---

### Pump PWM Control (via NPN Transistor)

```
Circuit: GPIO16 → PWM circuit → Base (2N2222)
         Collector (2N2222) → Pump control signal
         Emitter (2N2222) → GND
```

**Notes:**
- Similar PWM circuit to fan control
- PWM value 170 (~67% duty cycle) for pump ON
- Pump cycling protection in software (min 3min ON, 2min OFF)

---

### Status LED

```
ESP32 GPIO4 → 220Ω → LED Anode (+)
LED Cathode (-)  → GND
```

**Notes:**
- LED indicates system status with blink patterns
- 220Ω resistor limits current to safe level (~10mA at 3.3V)

---

## Complete Pin Assignment Summary

| GPIO | Function           | Notes                          |
|------|--------------------|--------------------------------|
| 2    | Heater Relay       | Digital output                 |
| 4    | Status LED         | Digital output + 220Ω resistor |
| 5    | DS18B20 Data       | 1-Wire bus + 4.7kΩ pull-up     |
| 16   | Pump PWM Control   | PWM output via transistor      |
| 17   | Fan PWM Control    | PWM output via transistor      |
| 18   | DHT22 Data         | Digital I/O + 10kΩ pull-up     |
| 19   | Button UP          | Input with internal pull-up    |
| 21   | OLED SDA           | I2C Data (default)             |
| 22   | OLED SCL           | I2C Clock (default)            |
| 23   | Button DOWN        | Input with internal pull-up    |
| 25   | Button MODE        | Input with internal pull-up    |

---

## Power Requirements

- **ESP32:** 3.3V @ ~500mA (peak during WiFi)
- **OLED Display:** 3.3V @ ~20mA
- **DHT22:** 3.3V or 5V @ ~2.5mA
- **DS18B20:** 3.3V @ ~1.5mA

**Total:** ~550mA at 3.3V (use quality USB power supply rated for at least 1A)

---

## OLED Display Mounting Suggestions

1. **Breadboard Mount:** Insert display module directly into breadboard
2. **Panel Mount:** Use M2 screws if display board has mounting holes
3. **3D Printed Enclosure:** Design custom case with cutout for display
4. **Acrylic Panel:** Laser-cut or drill holes for display and buttons

---

## Button Layout Suggestions

```
┌─────────────────┐
│  OLED DISPLAY   │
│   128 x 64      │
└─────────────────┘
  [UP] [DOWN] [MODE]
```

Alternative vertical layout:
```
┌─────────────────┐
│  OLED DISPLAY   │
│   128 x 64      │
└─────────────────┘

    [ MODE ]
    [  UP  ]
    [ DOWN ]
```

---

## Testing Procedure

### 1. Test OLED Display
- Upload code and check serial monitor for "SSD1306 OLED initialized"
- Display should show startup message, then current status

### 2. Test Buttons
- Press UP/DOWN buttons and verify temperature changes on display
- Press MODE button and verify mode cycling
- Long-press MODE and verify fan mode changes (in COOL/FAN modes)
- Check serial monitor for button press debug messages

### 3. Test Sensors
- Verify temperature readings from DS18B20
- Verify humidity readings from DHT22
- Both should display on OLED and in serial monitor

### 4. Test Control Outputs
- Verify heater relay activates in HEAT mode
- Verify fan PWM in COOL mode
- Verify pump PWM in COOL mode

---

## Troubleshooting

### OLED Display Not Working
- Check I2C address (try 0x3D if 0x3C doesn't work)
- Verify SDA/SCL connections (try swapping if using wrong default pins)
- Check power supply (3.3V, not 5V if display is 3.3V only)
- Run I2C scanner sketch to detect device

### Buttons Not Responding
- Verify buttons are normally-open (NO) type
- Check connections (one side to GPIO, other to GND)
- Test button continuity with multimeter
- Verify no external pull-down resistors (internal pull-ups are used)

### Display Shows Wrong WiFi Status
- Check WiFi credentials in credentials.h
- Verify WiFi signal strength in location
- Check serial monitor for WiFi connection messages

---

## Safety Warnings

⚠️ **HIGH VOLTAGE WARNING**
- Heater relay controls AC mains voltage
- Ensure proper insulation and isolation
- Use qualified electrician if unsure
- Follow local electrical codes

⚠️ **GENERAL SAFETY**
- Disconnect power before wiring
- Double-check polarity (especially for OLED and sensors)
- Use proper wire gauge for current loads
- Keep water away from electronics
- Use in well-ventilated area (evaporative cooler produces humidity)

---

## Additional Notes

- All GPIO assignments can be changed in [config.h](include/config.h)
- Adjust TEMP_ADJUST_STEP in config.h to change temperature increment (default 0.5°C)
- Button debounce time can be adjusted in config.h (default 50ms)
- Display update interval can be changed in config.h (default 1 second)
