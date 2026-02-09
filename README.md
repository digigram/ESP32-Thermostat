# ESP32 Thermostat

HomeAssistant-integrated thermostat with heating, cooling, and fan control.

## Features

- **Multiple modes**: Heat, Cool, Fan Only
- **Variable fan speed**: PWM-controlled with quiet/normal/blast presets
- **MQTT integration**: Full HomeAssistant discovery support
- **Temperature control**: Dallas DS18B20 sensor with safety shutdown
- **Status LED**: Visual feedback via blink patterns
- **Configurable parameters**: Remotely tune fan speed curves via MQTT

## Project Structure

```
Thermostat/
├── platformio.ini          # PlatformIO configuration
├── include/
│   ├── config.h           # Pin definitions and constants
│   ├── state.h            # Global state structure
│   ├── mqtt.h             # WiFi and MQTT module
│   ├── temperature.h      # Temperature sensor module
│   ├── control.h          # Heater/cooler/fan control
│   └── led.h              # Status LED module
├── src/
│   ├── main.cpp           # Main program (setup/loop)
│   ├── mqtt.cpp           # MQTT implementation
│   ├── temperature.cpp    # Temperature sensor implementation
│   ├── control.cpp        # Control logic implementation
│   └── led.cpp            # LED patterns implementation
└── Thermostat.ino         # Original Arduino sketch (legacy)
```

## Hardware

- **ESP32 DevKit**
- **Dallas DS18B20** temperature sensor (GPIO 5)
- **Heater relay** (GPIO 2)
- **Pump control** (GPIO 17, PWM with NPN transistor)
- **Fan control** (GPIO 16, PWM with RC filter + NPN pull-down)
- **Status LED** (GPIO 4)

See circuit details in [config.h](include/config.h).

## Building and Uploading

### Prerequisites

Install [PlatformIO](https://platformio.org/install) via VSCode extension or CLI.

### Configuration

Edit [include/config.h](include/config.h) and set:
- WiFi credentials (`WIFI_SSID`, `WIFI_PASS`)
- MQTT broker address (`MQTT_SERVER`)
- MQTT credentials if needed (`MQTT_USER`, `MQTT_PASS`)

### Build

```bash
# PlatformIO CLI
pio run

# Or use VSCode PlatformIO extension: Build (Ctrl+Alt+B)
```

### Upload

```bash
# Auto-detect port
pio run --target upload

# Specify port (Windows)
pio run --target upload --upload-port COM3

# Specify port (Linux/Mac)
pio run --target upload --upload-port /dev/ttyUSB0

# Or use VSCode PlatformIO extension: Upload (Ctrl+Alt+U)
```

### Monitor Serial

```bash
pio device monitor

# Or use VSCode PlatformIO extension: Monitor (Ctrl+Alt+S)
```

## Usage

### HomeAssistant Integration

The device auto-discovers in HomeAssistant via MQTT. After first boot:

1. Check Configuration → Devices & Services → MQTT
2. Find "ESP32 Thermostat"
3. Add to dashboard

### MQTT Topics

**State topics** (published by device):
- `homeassistant/climate/thermostat/temperature` - Current temperature
- `homeassistant/climate/thermostat/mode` - Current mode
- `homeassistant/climate/thermostat/action` - Current action
- `homeassistant/climate/thermostat/fan` - Fan speed (0-100%)
- `homeassistant/climate/thermostat/fan_mode` - Fan mode preset

**Command topics** (subscribe to control):
- `homeassistant/climate/thermostat/mode/set` - Set mode (off/heat/cool/fan_only)
- `homeassistant/climate/thermostat/temperature/set` - Set target temperature
- `homeassistant/climate/thermostat/fan_mode/set` - Set fan mode (quiet/normal/blast)

### LED Status Patterns

- **Off**: Power off
- **Steady on**: Fan only mode
- **Single blink**: Idle
- **Double blink**: Heating
- **Triple blink**: Cooling

## Development

### Adding Features

- **New hardware**: Add pins to [config.h](include/config.h)
- **New state variables**: Add to `ThermostatState` in [state.h](include/state.h)
- **New MQTT topics**: Add to [mqtt.cpp](src/mqtt.cpp) and [config.h](include/config.h)
- **New control logic**: Modify [control.cpp](src/control.cpp)

### Debug Output

Enable debug output in [platformio.ini](platformio.ini):

```ini
build_flags =
    -DENABLE_DEBUG
```

Disable by removing or commenting out the flag.

## Migration from Arduino IDE

The original Arduino sketch ([Thermostat.ino](Thermostat.ino)) is preserved for reference. The PlatformIO version is functionally identical but split into logical modules for better maintainability.

## License

DIY Project - Use freely
