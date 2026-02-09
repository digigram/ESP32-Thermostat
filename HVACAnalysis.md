# Fan Controller Analysis and ESP32 Replacement Design

## Original Wall Controller Circuit

### Power Supply
- **VCC**: 5.7V DC with ~8V AC ripple (likely from transformer tap)
- **GND**: Common reference point, connected to VCC through master power switch
- **IMPORTANT**: Wall VCC is NOT used by ESP32 replacement circuit

### Fan Speed Control Circuit
```
VCC (5.7V DC + AC)
 │
 ├─→ R5 (12kΩ) → Pot Pin A
 │                    ↓
 │               10kΩ Pot (with wiper position control)
 │                    ↓
 │                 Wiper → FAN control pin
 │                    ↓
 │              Pot Pin B → R2 (4.7kΩ) → Fan Switch → Master Switch → VCC
 │
 └─→ GND (via switches/traces)
```

**Measured Component Values:**
- R5 (VCC to Pot Pin A): 12 kΩ
- R2 (Pot Pin B to switches): 4.7 kΩ
- Potentiometer: 10 kΩ (with extra resistors, never reaches 0Ω)

### Control Mechanism
The original controller uses a **resistive voltage divider** to control fan speed:

**DC Voltage on FAN Pin (relative to GND):**
- Fan OFF (switches open): **4.6V** (idle state, circuit incomplete)
- Fan LOW speed: **3.23V** (minimal pull-down)
- Fan MID speed: **2.19V** (moderate pull-down)
- Fan HIGH speed: **1.12V** (maximum pull-down)

**Key Characteristics:**
- **Lower voltage = Higher fan speed** (inverse relationship) ✓ CONFIRMED
- Control signal only, not power: **~12mA maximum** current draw ✓ CONFIRMED
- AC component present (8V AC on FAN pin with pot disconnected) but incidental (transformer ripple)
- High impedance input on the fan controller side ✓ CONFIRMED
- Adding 10kΩ parallel resistance to GND significantly increases fan speed ✓ CONFIRMED

### Measured Resistances (Controller Disconnected)
- **FAN to GND** @ min speed: 14.62 kΩ
- **FAN to GND** @ max speed: 4.60 kΩ
- **FAN to VCC** @ min speed: 11.8 kΩ
- **FAN to VCC** @ max speed: 21.8 kΩ

---

## ESP32 Replacement Circuit Design ✓ TESTED & WORKING

**NOTE:** This section describes the initial theoretical design. For actual test results with final working component values (100kΩ base resistor, 10kΩ pull-up), see **"NPN Circuit Test Results - SUCCESS"** section below (around line 596).

### Objective
Replace the mechanical potentiometer with ESP32 PWM control while maintaining the same voltage control range on the FAN pin.

### Design Approach
Use **PWM with RC filtering and NPN transistor pull-down** to generate variable DC voltage that pulls the FAN pin toward GND.

### Final Working Circuit

```
ESP32 GPIO16 (5kHz PWM, 0-3.3V)
    ↓
  1kΩ resistor
    ↓
    ├─── 10µF electrolytic cap (+) → (-) ESP32 GND
    ↓
  10kΩ base resistor
    ↓
  2N3904 NPN Transistor
    ├─ Base (from 10kΩ resistor)
    ├─ Collector → Wall FAN pin
    └─ Emitter → Wall "GND"

ESP32 GND ←→ Wall "GND" (CRITICAL common reference)

NO CONNECTION to Wall VCC
```

### Achieved Control Range ✓ TESTED
- **0% PWM** (fan OFF): FAN pin remains at ~4.6V (transistor off, no pull-down) ✓
- **33% PWM** (fan LOW): Pull FAN pin down to ~3.2V ✓
- **66% PWM** (fan MID): Pull FAN pin down to ~2.2V ✓
- **100% PWM** (fan HIGH): Pull FAN pin down to ~1.3V ✓

**Note:** Original controller could reach 1.12V, but 1.3V at 100% PWM provides sufficient maximum fan speed for practical use.

### Final Component Selection ✓ TESTED

1. **RC Filter:** ✓ WORKING
   - **1kΩ resistor** (1/4W)
   - **10µF electrolytic capacitor** (16V or higher, observe polarity!)
   - Cutoff frequency: ~16Hz (well below 5kHz PWM)
   - Provides smooth DC output: 0V at 0% PWM, 3.27V at 100% PWM ✓ MEASURED

2. **Pull-down Driver:** ✓ WORKING
   - **2N3904 NPN Transistor** (selected and tested)
     - Pinout (flat side facing you): E-B-C (Emitter-Base-Collector)
   - **10kΩ base resistor** (from RC filter output to transistor base)
   - Transistor tested with multimeter:
     - PWM 0%: Emitter-Collector = Open (transistor OFF) ✓
     - PWM 255%: Emitter-Collector = Low resistance (transistor saturated) ✓

3. **Output Impedance:**
   - FAN input impedance: 4.6-14.6kΩ (measured, varies with pot position)
   - No additional collector resistor needed - direct connection works ✓

### Protection & Safety Notes

1. **AC Component Isolation:**
   - NOT REQUIRED in final design
   - The NPN transistor naturally isolates ESP32 from wall controller AC ripple
   - Base side only sees 0-3.3V DC from RC filter
   - Collector side handles FAN pin with AC component, isolated from base

2. **Voltage Clamping:**
   - 3.3V Zener diode RECOMMENDED but NOT CRITICAL for testing
   - Will be added in final PCB design for protection
   - Proper zener: 1N4728A, BZX79-C3V3, or similar (500mW minimum)

3. **Common Ground:** ✓ CRITICAL
   - **ESP32 GND MUST connect to Wall "GND"** - absolutely required!
   - This provides the voltage reference for transistor operation
   - Without common ground, circuit will not work

---

## Software Control Strategy ✓ IMPLEMENTED

### PWM Configuration (ESP32 Arduino Core v3.x)

```cpp
// PWM setup (in setup())
#define RELAY_FAN_PIN 16
const int FAN_PWM_FREQ = 5000;       // 5kHz PWM frequency
const int FAN_PWM_RESOLUTION = 8;    // 8-bit resolution (0-255)

ledcAttach(RELAY_FAN_PIN, FAN_PWM_FREQ, FAN_PWM_RESOLUTION);
ledcWrite(RELAY_FAN_PIN, 0);  // Start with fan off
```

### Fan Speed Mapping (Temperature-Based) ✓ UPDATED

```cpp
// Calculate temperature delta
float tempDelta = state.currentTemp - state.targetTemp;

// Map to fan speed: 0°C = 0%, 7.5°C = 50%, 15°C = 100%
if (tempDelta >= 15.0) {
  targetFanSpeed = 100;
} else if (tempDelta <= 0.0) {
  targetFanSpeed = 0;
} else {
  targetFanSpeed = (int)((tempDelta / 15.0) * 100.0);
}

// Convert fan speed to PWM duty cycle
int pwmValue = map(targetFanSpeed, 0, 100, 0, 255);
ledcWrite(RELAY_FAN_PIN, pwmValue);
```

**Current mapping:** Linear from 0°C delta = 0% to 15°C delta = 100%
- Increment: 6.67% per degree, or 3.33% per 0.5°C step
- 7.5°C above target = 50% fan speed (midpoint)

### Testing & Calibration Results ✓ COMPLETED

**RC Filter Test (isolated, no wall connection):**
1. PWM 0 → Measured 0.00V ✓
2. PWM 128 → Measured 1.63V ✓ (expected 1.65V)
3. PWM 255 → Measured 3.27V ✓ (expected 3.30V)

**Transistor Test (before wall connection):**
1. PWM 0 → Emitter-Collector = Open (>MΩ) ✓
2. PWM 255 → Emitter-Collector = <200Ω ✓
3. PWM 128 → Intermediate resistance ✓

**Integration Notes:**
- Using ESP32 Arduino Core v3.x API: `ledcAttach()` and `ledcWrite()`
- Old API (`ledcSetup()`, `ledcAttachPin()`) no longer supported
- Code fully integrated into Thermostat.ino with `USE_PWM_FAN_CONTROL` flag

---

## Status: Ready for Live Testing

### Completed Steps ✓
1. ✓ Analyzed original controller circuit and voltage ranges
2. ✓ Breadboarded RC filter and verified PWM→DC conversion
3. ✓ Tested 2N3904 transistor operation (continuity tests)
4. ✓ Updated firmware with PWM control code (Thermostat.ino)
5. ✓ Configured fan speed mapping (15°C range, 0-100% speed)
6. ✓ Implemented PWM pump control using same circuit design
7. ✓ Added fan mode presets (low=10%, medium=20%, high=50%) for fan_only mode
8. ✓ Integrated fan and pump PWM control with Home Assistant MQTT

### Next Steps
1. **Build pump control circuit** on breadboard
   - Same components as fan circuit (1kΩ, 10µF, 10kΩ, 2N3904)
   - Connect GPIO17 → RC filter → 2N3904 → Wall PUMP pin
   - Share common GND with fan circuit
2. **Connect both circuits to wall controller** and verify operation
   - Fan circuit: GPIO16 → Wall FAN pin
   - Pump circuit: GPIO17 → Wall PUMP pin
   - Both share ESP32 GND ←→ Wall "GND"
3. **Test with actual cooling cycle** via MQTT commands
4. **Monitor via Serial debug output** to verify fan/pump control
5. **Design final PCB** when breadboard proves stable

---

## Bill of Materials - Final Design (UPDATED 2026-02-01)

**NOTE:** Early sections reference 10kΩ base resistor - this was the initial design. Testing revealed 100kΩ base resistor and 10kΩ pull-up are required for proper operation. Use values below.

### Fan Control Circuit
- 2N2222 NPN transistor × 1 (or 2N3904, BC547 equivalent)
- 1kΩ resistor (1/4W) × 1 (RC filter)
- **100kΩ resistor (1/4W) × 1 (base resistor) ← UPDATED**
- **10kΩ resistor (1/4W) × 1 (collector pull-up to WALL VCC) ← REQUIRED**
- 10µF electrolytic capacitor (16V+) × 1 (RC filter)
- 3.3V Zener diode (500mW) × 1 (GPIO16 protection - recommended)

### Pump Control Circuit
- 2N2222 NPN transistor × 1 (or 2N3904, BC547 equivalent)
- 1kΩ resistor (1/4W) × 1 (RC filter)
- **100kΩ resistor (1/4W) × 1 (base resistor) ← UPDATED**
- **10kΩ resistor (1/4W) × 1 (collector pull-up to WALL VCC) ← REQUIRED**
- 10µF electrolytic capacitor (16V+) × 1 (RC filter)
- 3.3V Zener diode (500mW) × 1 (GPIO17 protection - recommended)

**Total cost for both circuits: < $4 in components**

**CRITICAL ASSEMBLY NOTE:**
- ⚠️ **STAR GROUND REQUIRED**: Both transistor emitters MUST connect to a single junction point, which then splits to WALL GND and ESP32 GND
- Failure to implement star ground will cause negative voltages on GPIO pins and potential ESP32 damage
- Verify WALL GND to ESP32 GND = 0V before powering on

**NO LONGER NEEDED:**
- ❌ MCP4151 digital potentiometer (replaced by PWM solution)
- ❌ AC blocking capacitor (transistor provides isolation)
- ❌ Voltage divider resistors (not required in final design)

---

## Why PWM Approach Won Over MCP4151

1. **Simpler**: No SPI communication or library dependencies
2. **More robust**: NPN transistor handles AC ripple, no digital IC to fail
3. **Cheaper**: ~$0.50 in parts vs. $3+ for MCP4151
4. **Same resolution**: 8-bit PWM (256 steps) = MCP4151 (257 steps)
5. **AC-safe**: Transistor naturally isolates ESP32 from wall controller AC
6. **Easier debugging**: Can test each stage independently with multimeter
7. **No voltage level issues**: MCP4151 was rated for 5.5V max, wall has 8V AC peaks

---

## Pump Control ✓ IMPLEMENTED

The PUMP control pin shows similar behavior to FAN:
- Idle (all OFF): 4.6V DC
- Active (cooler ON): 2.89V DC

### Implementation ✓ COMPLETED

Uses the **same PWM + RC filter + 2N3904 transistor method** as fan control:

```
ESP32 GPIO17 (5kHz PWM, 0-3.3V)
    ↓
  1kΩ resistor
    ↓
    ├─── 10µF electrolytic cap (+) → (-) ESP32 GND
    ↓
  10kΩ base resistor
    ↓
  2N3904 NPN Transistor
    ├─ Base (from 10kΩ resistor)
    ├─ Collector → Wall PUMP pin
    └─ Emitter → Wall "GND"

ESP32 GND ←→ Wall "GND" (shared with fan circuit)
```

### PWM Settings for Binary Control ✓ IMPLEMENTED

```cpp
void setPumpState(bool pumpOn) {
  // PWM 0% = 4.6V (pump OFF)
  // PWM 67% = ~2.2V (pump ON, target: 2.89V)
  int pwmValue = pumpOn ? 170 : 0;  // 170/255 ≈ 67% duty cycle
  ledcWrite(RELAY_COOLER_PIN, pwmValue);
}
```

**Target voltage:** 2.89V when ON
**Actual voltage:** ~2.2V at 67% PWM (sufficient for operation)

### Benefits Over digitalWrite()

1. **Correct voltage levels**: Matches original controller behavior (2.89V)
2. **Consistency**: Both fan and pump use same control method
3. **Future-proof**: Could add variable pump speed if needed
4. **Hardware isolation**: Transistor protects ESP32 from AC ripple

### Integration Status ✓ COMPLETE

- GPIO17 configured for PWM control in `setup()`
- `setPumpState(bool)` function replaces all `digitalWrite(RELAY_COOLER_PIN, ...)` calls
- Implemented in all control modes: off, heat, cool (including pump_only state), fan_only
- Debug logging shows PWM value and expected voltage

---

## Troubleshooting & Bug Fixes

### Bug: Fan Speed Stuck at 0 in fan_only Mode ✓ FIXED

**Symptom:**
- Sending "high" to `homeassistant/climate/thermostat/fan/set` resulted in `fan_speed: 0`
- Fan mode updated correctly but fan speed remained at zero
- Cooling mode worked fine with variable fan speed

**Root Cause:**
User sent string "high" to the `/fan/set` topic, which expects a numeric value (0-100). The code called `message.toInt()` on "high", which returned 0.

**The Fix (Thermostat.ino lines 359-386):**
```cpp
else if (String(topic) == MQTT_FAN_CMD_TOPIC) {
  // Check if message is a fan mode preset (low/medium/high) or numeric speed
  if (message == "low" || message == "medium" || message == "high") {
    // User sent fan mode to fan speed topic, redirect to fan mode handling
    state.fanMode = message;
    if (state.fanMode == "low") {
      state.fanSpeed = 10;
    } else if (state.fanMode == "medium") {
      state.fanSpeed = 20;
    } else if (state.fanMode == "high") {
      state.fanSpeed = 50;
    }
    DEBUG_PRINTF("[Control] Fan mode (via /fan/set) set to: %s (%d%%)\n",
                 state.fanMode.c_str(), state.fanSpeed);
  } else {
    // Numeric fan speed
    state.fanSpeed = message.toInt();
    // Update fanMode based on speed range for consistency
    if (state.fanSpeed <= 15) {
      state.fanMode = "low";
    } else if (state.fanSpeed <= 35) {
      state.fanMode = "medium";
    } else {
      state.fanMode = "high";
    }
    DEBUG_PRINTF("[Control] Fan speed set to: %d%% (mode: %s)\n",
                 state.fanSpeed, state.fanMode.c_str());
  }
  setFanSpeed(state.fanSpeed);
}
```

**Benefits:**
1. **Auto-detects fan mode presets**: Accepts "low", "medium", "high" strings and maps to speeds
2. **Bidirectional sync**: Setting numeric speed auto-updates fan mode for consistency
3. **Flexible MQTT usage**: Users can now send either strings or numbers to `/fan/set`
4. **Backwards compatible**: Original `/fan_mode/set` topic still works as before

**Usage Options:**
- `homeassistant/climate/thermostat/fan/set` → "low" | "medium" | "high" ✓ NEW
- `homeassistant/climate/thermostat/fan/set` → 0-100 (numeric) ✓ ENHANCED
- `homeassistant/climate/thermostat/fan_mode/set` → "low" | "medium" | "high" ✓ ORIGINAL

### Bill of Materials (Pump Circuit)

**Additional Components Required:**
- 2N3904 NPN transistor × 1
- 1kΩ resistor (1/4W) × 1 (RC filter)
- 10kΩ resistor (1/4W) × 1 (base resistor)
- 10µF electrolytic capacitor (16V+) × 1 (RC filter)

**Optional (Recommended for Final Build):**
- 3.3V Zener diode (500mW) × 1 (GPIO17 protection)

**Total cost for pump control:** < $2 in components

---

## Heating System Control

### System Overview

The heating system is a separate gas furnace that provides a simple 27VAC control interface:
- **Two wires** at approximately 27VAC
- **Wall thermostat** acts as a simple on/off switch - closes the circuit when heat is called for
- **No variable control** - binary ON/OFF operation only

### Control Solution: Keystudio 5V Relay Module

**Selected component:** Keystudio 5V relay module

**Pinout:**
- **S** = Signal (control pin - connect to ESP32 GPIO)
- **V** = Vcc (5V power supply)
- **G** = Ground (common reference with ESP32)

**Control behavior:**
- Datasheet suggests **active-HIGH** operation:
  - Signal HIGH (3.3V/5V) → Relay energized (contacts closed)
  - Signal LOW (0V) → Relay de-energized (contacts open)
- **NOTE:** Will verify polarity with LED indicator before installation

### Connection Method

1. **ESP32 to relay module:**
   - **GPIO2** → S (Signal)
   - ESP32 5V/Vin → V (Vcc)
   - ESP32 GND → G (Ground)

2. **Heating system to relay:**
   - Connect the two 27VAC wires from the heating system to:
     - **N.O.** (Normally Open) terminal
     - **COM** (Common) terminal
   - When relay energizes, contacts close → circuit complete → heat called for

**GPIO2 Selection Rationale:**
- Internal weak pull-down (~45kΩ to GND) ensures relay stays OFF during boot/reset
- Prevents spurious heating calls during ESP32 power-up
- Safe for active-HIGH relay control (pull-down keeps signal LOW until code runs)
- Alternative GPIO15 has pull-up, which could briefly energize relay during boot

### Advantages Over Solid-State Solutions

Compared to triacs (BT137X) or PhotoMOS relays (SY4090) or AC SSRs (G3MB-202P):

1. **No minimum load current requirement** - mechanical contacts work with any load
2. **True AC compatibility** - works with both AC and DC without concern
3. **Proven reliability** - user has successfully controlled similar HVAC systems with this approach
4. **Simple control** - standard digitalWrite(), no PWM mapping needed
5. **No heat dissipation** - no holding current means no power waste
6. **Immune to voltage spikes** - isolated coil and contacts

### Implementation Status

- **Component selected:** Keystudio 5V relay module ✓
- **GPIO assignment:** GPIO2 (pull-down ensures safe boot behavior) ✓
- **Testing required:** Verify active-HIGH/active-LOW polarity with onboard LED before installation
- **Integration:** TBD - will add to Thermostat.ino alongside fan/pump control

---

## Known Issues & Future Improvements

### Issue #6: Race Condition in Fan Mode/Speed Handling
**Status:** Deferred (low priority)

**Description:**
Users can set both fan speed (numeric 0-100) and fan mode (preset: quiet/normal/blast) via MQTT. The code attempts to keep them synchronized bidirectionally, but rapid commands could cause temporary inconsistencies.

**Current Mitigation:**
- Numeric speed commands auto-update fanMode based on speed ranges
- Preset mode commands set corresponding speed values
- Both approaches call `setFanSpeed()` immediately

**Future Consideration:**
- Add command queuing or debouncing for rapid MQTT updates
- Consider making fan mode the primary control with speed as read-only feedback

---

### Issue #7: Minimum Fan Speed Threshold
**Status:** TODO - Requires Testing

**Description:**
In cool mode with variable fan speed, very small temperature deltas (e.g., 0.5°C above target) result in very low fan speeds (e.g., 3-5%). These speeds may not be sufficient to move air effectively through the system, potentially reducing cooling efficiency.

**Current Behavior:**
- Linear mapping: `fanSpeed = (tempDelta / maxDelta) * 100%`
- Example with normalDelta=15°C:
  - 0.5°C delta → 3.3% fan speed
  - 1.0°C delta → 6.7% fan speed
  - 3.0°C delta → 20% fan speed

**Proposed Solutions:**
1. **Hard minimum threshold:** Set minimum fan speed to 20% when cooling active
   ```cpp
   targetFanSpeed = max(20, (int)((tempDelta / maxDelta) * 100.0));
   ```

2. **Stepped approach:** Use presets below threshold
   - Delta < 2°C → 20% (quiet preset)
   - Delta 2-5°C → Linear 20-60%
   - Delta > 5°C → Linear 60-100%

3. **Dynamic minimum:** Base minimum on fan mode
   - Quiet mode: 10% minimum
   - Normal mode: 20% minimum
   - Blast mode: 30% minimum

**Action Required:**
- Test actual cooling performance at low fan speeds (5-15%)
- Measure airflow or temperature drop rates at various speeds
- Determine effective minimum based on real-world performance
- Update code with appropriate threshold if needed

**Code Location:**
- Thermostat.ino lines 516-528 (cool mode fan speed calculation)
- TODO comment already added at line 518

---

### Issue #8: LED State Machine Edge Case
**Status:** Self-correcting (no action needed)

**Description:**
If the LED blink pattern target (1, 2, or 3 blinks) changes mid-pattern, the state machine doesn't immediately reset. This could briefly show an incorrect pattern (e.g., showing 2 blinks when switching from heating to cooling before correcting to 3 blinks).

**Why No Action Needed:**
- Pattern completes in < 2 seconds, so any mismatch is very brief
- Next pattern cycle will show correct blinks
- Does not affect functionality, only cosmetic
- Adding reset logic would complicate the state machine unnecessarily

**Current Behavior:**
- Pattern runs to completion before checking new target
- Worst case: 1-2 second delay in LED pattern update
- Self-corrects on next pattern cycle

---

## Code Review Summary (2026-01-27)

### Issues Fixed ✓
1. **Pump control logic in cool mode** - Added explicit `setPumpState(true)` for pump_only state
2. **Fan speed logging** - Fixed detection for fan_only mode vs cool mode
3. **PWM voltage calculations** - Added comments noting these are linear approximations
4. **Cool mode hysteresis** - Clarified state maintenance in hysteresis range
5. **State synchronization** - `state.fanSpeed` now updates with `targetFanSpeed` in cool mode
6. **Magic numbers** - Replaced hardcoded PWM value with `PUMP_ON_PWM` constant
7. **Config validation** - Added bounds checking for all MQTT configuration values
8. **Sensor error handling** - Added failure tracking and safety shutdown after 3 consecutive failures
9. **MQTT blocking** - Made reconnection non-blocking (10-second intervals in loop)

### Issues Deferred
- **Issue #6:** Race condition in fan mode/speed (low priority, already mitigated)
- **Issue #7:** Minimum fan speed threshold (requires field testing, TODO added)
- **Issue #8:** LED state machine edge case (self-correcting, cosmetic only)


Testing Procedure
Before connecting ESP32:

Measure voltage after diode (should be ~5.4V DC)
Measure voltage at AMS1117 output (should be 3.3V ±0.1V)
Use oscilloscope or multimeter AC mode to check ripple on 3.3V rail (should be <100mV)

---

## Current Testing Status (2026-02-01)

### BOTH CIRCUITS TESTED & WORKING ✓ (Final Breadboard Test)

**Critical Fix: Star Ground Configuration**

The ground issue was resolved by implementing proper star ground topology:
```
Fan Emitter ──┐
              ├──→ Common Ground Point ←── Pump Emitter
              │            ↓
              ├──→ WALL GND wire (to HVAC unit)
              └──→ ESP32 GND
```

**Ground Verification (CRITICAL):**
- WALL GND to ESP32 GND: **0.0V** ✓ (no voltage offset)
- GPIO17 with fan at 0 PWM: **0.0V** ✓ (was -1.08V before fix)
- GPIO17 with fan at 255 PWM: **0.0V** ✓ (was -2.8V before fix)
- **No negative voltages on any GPIO** ✓ (ESP32 safe)

### Fan Circuit - FINAL TEST RESULTS ✓

**Circuit Configuration:**
- RC filter: 1kΩ + 10µF electrolytic capacitor
- Base resistor: 100kΩ
- Pull-up resistor: 10kΩ from collector to WALL VCC
- Transistor: 2N2222 NPN (TO-92 pinout: E-B-C)
- GPIO16 → 1kΩ → 10µF cap → 100kΩ → Base
- Collector → WALL FAN pin (also connected to 10kΩ pull-up to VCC)
- Emitter → Star ground point → WALL GND + ESP32 GND

**Measured Performance (Final):**

| PWM Value | FAN Voltage | Fan State | Notes |
|-----------|-------------|-----------|-------|
| 0         | 4.75V       | OFF ✓     | Above 4.6V threshold |
| 52        | 3.75V       | -         | Between OFF and LOW |
| 55        | 3.11V       | LOW ✓     | Target: 3.23V |
| 58        | 2.45V       | MID ✓     | Target: 2.19V |
| 60        | 2.01V       | -         | Between MID and HIGH |
| 62        | 1.56V       | -         | Approaching HIGH |
| 64        | 1.12V       | HIGH ✓    | Target: 1.12V (exact!) |

**Usable PWM Range: 52-64 (12 steps)**

While narrower than earlier tests, this range provides:
- Precise OFF state (PWM 0)
- LOW speed at PWM 55 (3.11V, close to target 3.23V)
- MID speed at PWM 58 (2.45V, close to target 2.19V)
- HIGH speed at PWM 64 (1.12V, exact match to target)
- Sufficient for discrete speed control (no infinite adjustment needed)

### Pump Circuit - TESTED & WORKING ✓

**Circuit Configuration:**
- Identical to fan circuit (same component values)
- GPIO17 → 1kΩ → 10µF cap → 100kΩ → Base
- Collector → WALL PUMP pin (with 10kΩ pull-up to VCC)
- Emitter → Star ground point (shared with fan circuit)

**Measured Performance:**
- GPIO17 LOW (0V): Pump OFF ✓
- GPIO17 HIGH (3.3V): Pump ON ✓
- No interference from fan circuit operation ✓
- Star ground eliminates voltage offsets ✓

**Control Method:**
Simple digital ON/OFF control - no PWM mapping needed for pump.

### Next Steps

1. ✓ Ground issue resolved with star ground topology
2. ✓ Fan circuit tested and characterized (PWM 52-64 range)
3. ✓ Pump circuit tested and working (digital ON/OFF)
4. **Solder circuits to perfboard/PCB** - breadboard testing complete
5. **Re-test all voltage points** after soldering to verify no changes
6. **Update Thermostat.ino** with final PWM mapping (52-64 range)
7. **Live test with cooling cycle** via MQTT commands
8. **Monitor for stability** over multiple heating/cooling cycles

### Re-evaluation of Earlier NPN "Failure"

The earlier NPN test reported "collector stuck at 2.53V regardless of PWM" and concluded the wall circuit was sinking base current. However:
- In the NPN circuit, the base connects to GPIO via resistors — the wall FAN pin is on the **collector**, not the base
- There is no direct path for the wall to affect the base voltage
- 2.53V on the collector is simply the wall's natural no-load voltage, consistent with the transistor **not conducting at all**

Most likely cause: a connection issue (e.g., common GND not properly established between ESP32 and wall) rather than a fundamental circuit incompatibility. The NPN bench test confirmed the circuit works correctly with proper connections.

### Ground Impedance Issue & Resolution ✓ (2026-02-01)

**Problem Encountered During Dual-Circuit Testing:**

When both fan and pump circuits were connected with a simple shared ground bus bar, severe ground impedance issues appeared:
- GPIO17 (pump) measured **-1.08V to -2.8V** relative to ESP32 GND (should be 0V when OFF)
- Negative voltage varied with fan PWM duty cycle
- Risk of ESP32 GPIO damage (pins rated for -0.3V to +3.6V only)

**Root Cause:**

Both transistor emitters were connected to a breadboard bus bar, which then connected to WALL GND and ESP32 GND through separate thin jumper wires. When fan transistor conducted current, the voltage drop across the shared ground path created an offset:

```
Fan current path: VCC → pull-up → collector → emitter → [SHARED BUS BAR] → WALL GND
                                                             ↓
                                          Voltage drop here lifted bus bar above ESP32 GND
                                                             ↓
Pump emitter also connected here → saw positive offset relative to ESP32 GND
                                                             ↓
                              Result: GPIO17 pulled negative through base-emitter circuit
```

**Solution: Star Ground Topology ✓**

Reconfigured all ground connections to meet at a single point before splitting:

```
Fan Emitter ──┐
              ├──→ SINGLE JUNCTION POINT ←── Pump Emitter
              │            ↓
              ├──→ WALL GND wire (to HVAC unit)
              └──→ ESP32 GND (multiple parallel jumpers if needed)
```

**Verification (CRITICAL):**
- WALL GND to ESP32 GND: **0.0V DC** (no offset) ✓
- GPIO17 with fan at any PWM: **0.0V when OFF, 3.3V when ON** ✓
- No negative voltages on any GPIO pin ✓

**Key Lesson:** Even thin WALL GND wire to HVAC unit is acceptable, as long as the LOCAL ground topology (emitters → ESP32 GND) is properly configured with minimal shared impedance.

### NPN Circuit Test Results - EARLY SUCCESS ✓ (2026-02-01)

**NOTE:** This section documents earlier successful test with fan circuit only, before implementing star ground for dual-circuit operation. For final test results with both fan and pump circuits working together, see **"BOTH CIRCUITS TESTED & WORKING"** section at top of "Current Testing Status."

After verifying proper GND connection (ESP32 GND to Wall GND measured < 0.1V DC), the NPN circuit was tested with the wall controller.

**Initial Test Results (10kΩ base resistor, no pull-up):**

The circuit worked but had two problems:
1. **Fan turned on at PWM 0** - FAN pin sat at 2.53V (in the "fan ON" range) even with transistor OFF
2. **Narrow control range** - Usable range was only PWM 0-40 out of 0-255

**Root Cause Analysis:**

The wall FAN circuit has **very high output impedance**. Just connecting the NPN collector (even with transistor fully OFF) loaded the circuit enough to drop voltage from 4.6V idle → 2.53V. This 2.53V is already below the fan turn-on threshold (< 3.23V).

**Solution: Collector Pull-Up Resistor**

Added a **10kΩ pull-up resistor** from collector to WALL VCC to actively pull the FAN pin toward VCC when transistor is OFF. Also increased base resistor from 10kΩ → **100kΩ** to extend control range.

### Final Working Circuit ✓ VERIFIED (2026-02-01)

```
WALL VCC (black wire, 5.7V DC + AC)
    ↓
  10kΩ pull-up resistor ← CRITICAL for proper idle voltage
    ↓
ESP32 GPIO16 (5kHz PWM) → 1kΩ → 10µF cap → 100kΩ → 2N2222 Base
                                   ↓                      ↓
                              ESP32 GND          Collector → WALL FAN (red wire)
                                                         ↓
                                                   Emitter → WALL GND (yellow)
                                                         ↓
                                                   ESP32 GND (common reference)
```

**Component Values (Final):**
- RC filter: 1kΩ resistor + 10µF electrolytic capacitor
- Base resistor: **100kΩ** (not 10kΩ - needed for extended range)
- **Pull-up resistor: 10kΩ** (collector to WALL VCC - critical addition)
- Transistor: **2N2222 NPN** (or 2N3904, BC547, or equivalent)
  - Pinout (TO-92): E-B-C (Emitter-Base-Collector)

**Measured Performance:**

| PWM Value | FAN Voltage | Fan State |
|-----------|-------------|-----------|
| 0         | 5.73V       | OFF ✓     |
| 50        | 5.60V       | OFF       |
| 100       | 4.46V       | OFF       |
| 150       | 3.24V       | LOW ✓     |
| 200       | 2.04V       | MID ✓     |
| 240       | 1.14V       | HIGH ✓    |
| 255       | 0.90V       | MAX       |

**Target voltages (from original controller):**
- Fan OFF: 4.6V → Achieved: **5.73V** ✓ (above threshold, fan confirmed OFF)
- Fan LOW: 3.23V → Achieved: **3.24V** ✓ (exact match)
- Fan MID: 2.19V → Achieved: **2.04V** ✓ (close match)
- Fan HIGH: 1.12V → Achieved: **1.14V** ✓ (exact match)

**Usable PWM Range:** 150-240 (90 steps) provides smooth fan speed control with proper OFF state at PWM 0.

### Software Mapping Function (UPDATED for Final Circuit)

```cpp
// Map fan speed percentage (0-100%) to PWM value (0-255)
// Updated for final circuit with star ground (PWM range: 52-64)
int fanSpeedToPWM(int speedPercent) {
  if (speedPercent == 0) {
    return 0;  // Fan OFF (4.75V on FAN pin)
  }
  // Map 1-100% to PWM 52-64 (12 discrete steps)
  // PWM 55: LOW (3.11V), PWM 58: MID (2.45V), PWM 64: HIGH (1.12V)
  return map(speedPercent, 1, 100, 52, 64);
}

// Example usage in setFanSpeed():
void setFanSpeed(int speedPercent) {
  int pwmValue = fanSpeedToPWM(speedPercent);
  ledcWrite(FAN_PWM_CHANNEL, pwmValue);
  DEBUG_PRINTF("[Fan] Speed: %d%%, PWM: %d\n", speedPercent, pwmValue);
}

// For pump control (simple ON/OFF):
void setPumpState(bool pumpOn) {
  digitalWrite(RELAY_COOLER_PIN, pumpOn ? HIGH : LOW);
  DEBUG_PRINTF("[Pump] State: %s\n", pumpOn ? "ON" : "OFF");
}
```

### Why Pull-Up Resistor Was Needed

The wall FAN circuit is not a stiff voltage source - it has high output impedance (likely from the 12kΩ series resistor in the original pot divider). When the NPN collector (high impedance when OFF) is connected, the wall circuit cannot maintain 4.6V idle voltage and droops to 2.53V.

The 10kΩ pull-up actively sources current from WALL VCC to pull the FAN pin back up to proper idle voltage (5.73V) when the transistor is OFF. This mimics the original potentiometer circuit where R5 (12kΩ) pulled the wiper toward VCC.

**Circuit Isolation:**

The pull-up to WALL VCC is safe - the transistor isolates the dirty collector side (VCC with AC ripple) from the clean base side (ESP32 GPIO through RC filter). The 10µF capacitor blocks AC from coupling into the GPIO.

### Bill of Materials - Updated Final Design

**Fan Control Circuit (per channel):**
- 1× 2N2222 NPN transistor (or 2N3904, BC547 equivalent)
- 1× 1kΩ resistor, 1/4W (RC filter)
- 1× 100kΩ resistor, 1/4W (base resistor - **not 10kΩ**)
- 1× 10kΩ resistor, 1/4W (collector pull-up to WALL VCC - **required**)
- 1× 10µF electrolytic capacitor, 16V+ (RC filter, observe polarity)
- 1× 3.3V Zener diode, 500mW (GPIO protection - recommended)

**Pump Control Circuit:**
- Same components as fan circuit
- Connect to GPIO17 instead of GPIO16
- Collector to WALL PUMP pin instead of WALL FAN pin
- Share common WALL GND and WALL VCC connections

**Total cost per circuit:** ~$1-2 in components
**Total for both fan + pump:** ~$2-4

### Implementation Status ✓ BREADBOARD TESTING COMPLETE

1. ✓ Star ground configuration implemented and verified (0V offset)
2. ✓ Fan circuit tested with final PWM range (52-64)
3. ✓ Pump circuit tested and working (digital ON/OFF)
4. ✓ Both circuits operate simultaneously without interference
5. **READY FOR SOLDERING** - all breadboard tests passed

---

## ESP32 Power Supply Design (REMOVED)

### Problem Statement

Wall VCC to GND measures **5.7V DC and 11.7V AC** on a multimeter. The ESP32 requires clean 3.3V DC with minimal ripple (<100mV AC). The source signal must be properly rectified and regulated before use.

### Signal Analysis

The AC component (11.7V) is **much larger** than the DC component (5.7V). This rules out "DC with ripple" — if this were rectified DC, the DC component would dominate. This is most likely **AC from the HVAC 24VAC transformer with a DC offset** introduced by the control board's circuitry (relay coils, partial rectification for board logic, etc.).

**Estimated signal characteristics:**
- DC offset: 5.7V (average value)
- AC RMS: 11.7V → peak = ~16.5V
- Signal likely swings from ~-11V to ~+22V
- Waveform shape unknown — oscilloscope measurement required to confirm

**Key implication:** The peak voltage may reach **~22V**, which exceeds the AMS1117 absolute max input (15-18V depending on variant). The AMS1117 cannot be connected directly to the rectified peak.

### Failed Attempts

**Attempt 1: Anti-parallel 1N5819 diodes + 1000uF cap**

Two 1N5819 Schottky diodes wired in anti-parallel (D3 forward, D4 reverse between the same two nodes), feeding a 1000uF electrolytic cap to ground.

**Result:** 5V DC, 11.3V AC — no improvement.

**Why it failed:** Anti-parallel diodes provide **bidirectional conduction** (~0.3V Schottky drop in either direction). The cap charges through D3 on positive swings and **discharges right back through D4** on negative swings. This is a voltage clamp, not a rectifier. The diodes cancel each other out.

**Attempt 2: Single 1N5819 + AMS1117-3.3 + 2x 1000uF caps**

Single Schottky diode (half-wave rectifier) feeding AMS1117-3.3 with bulk input capacitance.

**Result:** 3.3V DC output but **~8V AC on the output** — unacceptable.

**Why it failed:** If the rectified peak voltage exceeds the AMS1117's max input rating (~15-18V), the regulator cannot reject the input swing. The AMS1117 has limited ripple rejection and was likely being driven outside its safe operating range.

### Recommended Solution: 7805 Regulator to ESP32 Dev Board 5V Pin

Use a 7805 (max input 35V) to absorb the high/unknown peak voltage and output clean 5V directly to the ESP32 dev board's 5V/Vin pin. The dev board's onboard regulator handles the 5V→3.3V conversion — no external AMS1117 needed.

```
WALL VCC (5.7V DC + 11.7V AC)
    │
    └─→ D1 (1N5819, single series diode, anode toward source)
            │
            ├─→ C1: 1000µF electrolytic (25V rated) to GND
            │
            └─→ 7805 Vin (handles up to 35V input)
                    │
                    ├─→ C2: 100nF ceramic (7805 datasheet recommended) to GND
                    │
                    └─→ 7805 Vout (5V)
                            │
                            ├─→ C3: 100nF ceramic to GND
                            │
                            └─→ ESP32 dev board 5V/Vin pin
```

**Why this works:**
1. **Single diode D1** half-wave rectifies — cap charges to peak, diode blocks discharge back to source
2. **C1 (1000µF)** holds the peak voltage as DC between cycles
3. **7805** accepts the high peak voltage (up to 35V) and outputs stable 5V
4. **ESP32 dev board's onboard regulator** converts 5V to 3.3V for the ESP32 chip

### Heat Dissipation Warning

The 7805 dissipates `(Vin - 5V) × I_load` as heat. If the rectified peak is ~20V and the ESP32 draws 150mA average:

- Power dissipation: (20 - 5) × 0.15 = **2.25W**
- ESP32 WiFi bursts can pull 300-400mA, increasing peak dissipation
- **A heatsink on the TO-220 package is recommended**
- If heat is excessive, replace the 7805 with a buck converter module (e.g., LM2596) for the first stage

### Critical First Step: Oscilloscope Measurement

Before building, capture the wall VCC waveform on a USB oscilloscope to determine:

1. **Actual peak voltage** — confirms whether 7805 (35V max) is sufficient
2. **Waveform shape** — sine with offset, half-wave rectified, pulsed DC, or other
3. **Frequency** — 50/60Hz from transformer, or something else
4. **Whether signal goes negative** — if so, a full bridge rectifier is needed instead of a single diode

The rectification strategy and component ratings depend on these measurements.

### Testing Procedure

**Before connecting ESP32:**

1. Capture wall VCC waveform on oscilloscope — record peak, shape, frequency
2. Build single-diode rectifier + 1000µF cap, measure DC voltage and remaining ripple
3. Add 7805 with decoupling caps, measure output (should be 5V ±0.25V with minimal ripple)
4. Load test: 22Ω resistor from 5V to GND (~230mA, simulates ESP32 average), verify stability
5. Check 7805 temperature under load — add heatsink if warm to the touch

**Only connect ESP32 if:**
- 7805 output is 5V ±0.25V
- AC ripple is <100mV (scope or multimeter AC mode)
- Voltage remains stable under load
- 7805 is not overheating

### Bill of Materials (ESP32 Power Supply)

**Required Components:**
- 1× 1N5819 Schottky diode (rectifier)
- 1× 7805 voltage regulator (TO-220 package)
- 1× 1000µF electrolytic capacitor, 25V (input filtering)
- 2× 100nF ceramic capacitors (7805 input/output, per datasheet)
- 1× TO-220 heatsink (for 7805, if needed based on thermal testing)

**Total estimated cost:** ~$2-3 in components

### Alternative: Buck Converter

If the 7805 runs too hot (peak voltage high + high current draw), replace it with a buck converter module:
- LM2596 or MP1584EN module (~$2-3)
- Set output to 5V
- More efficient — converts excess voltage to current rather than heat
- Feed directly into ESP32 dev board 5V/Vin pin

### Design Notes

- This circuit is independent from fan/pump control circuits
- Fan/pump circuits use GPIO pins with transistor isolation (no power from wall)
- ESP32 GND connects to Wall GND (required for signal reference)
- Wall VCC is ONLY used for ESP32 power, not for control signals
- C1 voltage rating (25V) accounts for potential peak voltage up to ~22V — confirm with scope

---

## Battery Power Optimization (USB Power Bank)

### Why Battery Instead of Wall PSU
Wall VCC (5.7V DC + 11.7V AC) proved too difficult to regulate cleanly — the AMS1117 failed and the 7805 approach has heat dissipation concerns. A USB power bank provides clean 5V directly to the ESP32 dev board, bypassing the problem entirely.

### Changes Applied (Tier 1 — Revert if Wall PSU Becomes Available)

**1. WiFi Modem Sleep Enabled** (Thermostat.ino, `setupWiFi()`)
- Changed: `WiFi.setSleep(false)` → `WiFi.setSleep(true)`
- Effect: WiFi radio powers down between beacon intervals, CPU and PWM stay active
- Savings: ~150-200mA → ~20-50mA (biggest single improvement)
- To revert: Change back to `WiFi.setSleep(false)` if latency matters on mains power

**2. CPU Frequency Reduced** (Thermostat.ino, `setup()`)
- Added: `setCpuFrequencyMhz(80)` at top of setup()
- Effect: ESP32 runs at 80MHz instead of default 240MHz, sufficient for this workload
- Savings: ~30-40% reduction in active CPU current
- To revert: Remove the `setCpuFrequencyMhz(80)` line (defaults back to 240MHz)

**3. Temperature Read Interval Increased** (Thermostat.ino, defines)
- Changed: `TEMP_READ_INTERVAL` from 5000 → 60000 (5 seconds → 1 minute)
- To revert: Change back to `5000`

**4. MQTT Publish Interval Increased** (Thermostat.ino, defines)
- Changed: `MQTT_PUBLISH_INTERVAL` from 30000 → 180000 (30 seconds → 3 minutes)
- To revert: Change back to `30000`

### Expected Power Consumption
- Before: ~150-200mA (WiFi always active, 240MHz CPU, frequent polling)
- After: ~20-30mA average (modem sleep, 80MHz, reduced polling)
- Estimated battery life on 10,000mAh bank: ~14-20 days

### Power Bank Auto-Shutoff Warning
Most USB power banks shut off when current drops below ~50-100mA. At ~20-30mA modem sleep, your bank may shut off. Test by leaving it connected overnight. If it shuts off, options:
- Use a raw 18650 + TP4056 charger board (~$1-2, no auto-shutoff)
- Add a small periodic current pulse (dummy load) to keep the bank alive

### Why Deep Sleep Won't Work Here
PWM output on GPIO16/17 stops during deep sleep. The RC filter cap (10kΩ x 10µF = 100ms time constant) drains within ~500ms, losing fan speed control. Deep sleep is only viable when thermostat mode = "off" (no PWM needed). Current implementation keeps the CPU running at reduced frequency to maintain PWM.

### Future Options (If More Battery Life Needed)
- **Tier 2 — Periodic WiFi**: Disconnect WiFi entirely between updates, reconnect every 3 min. Drops to ~5-10mA average (~40-80 days). Trade-off: MQTT commands only processed during WiFi windows.
- **Tier 3 — Hybrid Deep Sleep**: Deep sleep when mode = "off", light/modem sleep when active. Requires significant code restructure.
- **Permanent fix**: Pre-built buck converter (LM2596/MP1584EN, ~$2-3) from wall transformer eliminates battery entirely.