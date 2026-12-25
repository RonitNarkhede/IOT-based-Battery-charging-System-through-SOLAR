# IOT-based-Battery-charging-System-through-SOLAR
 
**Third Year Mini Project, Electronics and Telecommunication Engineering, Savitribai Phule Pune University (SPPU)**
 
A mini project on controlling the charging of an EV battery using solar power. This is **Rev B**, a small bench prototype that measures voltage and current and switches a relay.
 
> **Safety:** Use only a 0–15 V DC supply limited to 1 A, with a resistive dummy load. Do **not** connect an EV battery, charger or solar panel. This board is not a charger or a protection system.
 
![PCB](docs/Solar-S3-PCB.png)
 
## Problem Statement
 
While charging a battery from solar power, the voltage and current must be monitored. Charging should stop when it is complete or when a safe limit is crossed. This project designs this monitor-and-disconnect stage for a safe bench setup.
 
## My Role: Project Lead
 
- Initiated the problem statement
- Decided the technical and software stack
- Designed the PCB
- Contributed to program debugging and hardware interfacing
 
## Components and Software
 
- ESP32-S3-DevKitC-1 (N8R8)
- ACS712-05B current sensor
- 51k / 10k voltage divider
- Omron G5LE-1 relay with AO3400A MOSFET driver
- 16×2 I2C LCD with PCA9306 level shifter (optional)
- Arduino IDE (C++)
- KiCad (2-layer PCB, 104 × 62 mm)
 
## Working
 
```
Supply (P2) -> Relay -> Current sensor -> Fuse -> Load (P3)
```
 
1. The ESP32 turns the relay on when the switch (P4) is closed after power-up.
2. It keeps reading the voltage and current.
3. The relay turns off if:
   - current stays below 0.10 A for 10 s (charging complete, demo only)
   - voltage goes above 15.5 V
   - current goes above 1.10 A
   - current flows in reverse (below −0.20 A)
4. It also stays off if the current sensor reading is wrong at start-up. Reset the board in that case.
5. After charging is complete or a fault occurs, open the switch to start again.
 
## Pin Connections
 
| Function | GPIO |
|---|---|
| Voltage sense | 4 |
| Current sense | 5 |
| Switch (P4) | 6 |
| LCD SDA / SCL | 8 / 9 |
| Relay | 21 |
 
## How to Run
 
1. Install the Arduino IDE and the **esp32** board package by Espressif.
2. Open `firmware/solar_s3_bench/solar_s3_bench.ino`.
3. Select **ESP32S3 Dev Module** and upload through the UART USB port.
4. Open the serial monitor at 115200 baud.
5. Connect a load to P3 (for example 47 Ω, 5 W) and set the supply on P2 to 12 V with a 0.5 A limit.
6. Close the switch. The relay should click and show about 12 V and 0.25 A.
 
Use only one power source for the board at a time. Disconnect the 5 V supply (P1) before connecting USB.
 
## Folder Structure
 
```
firmware/   Arduino code
hardware/   KiCad files, parts list, Gerbers
docs/       Schematic, layout and board images
```
 
## Status
 
- Schematic and PCB checks (ERC/DRC): 0 errors
- Code compiles successfully
- Hardware testing results: not recorded yet
 
## Future Scope
 
- Proper battery charging stage with BMS and protection
- Support for higher voltages with isolated sensing
- Data logging and remote monitoring
 
