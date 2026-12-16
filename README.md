# Smart Home Control System (ESP8266)

Bachelor thesis project, Electrical Engineering, Hellenic Mediterranean University (2025). Graded 10/10.

A scaled-down smart home controlled from a phone. An ESP8266 hosts a web dashboard and drives lighting, shutters, heating/cooling and a water heater in a cardboard model of a house.

![Model](Model.jpg) ![Room](room.png) ![Bathroom](bathroom.png)
![Schematic](schematic.png)
![Dashboard](dashboard.png)
![Shortcuts](shortcuts.png)

## Features

- **Web dashboard** (HTML, CSS, JavaScript) served directly by the ESP8266, with four pages: Scenarios, Actions, Rooms and Scheduled
- **Live status**: device states, temperature and clock update in real time
- **Lighting control** per room (living room and kitchen, bathroom, bedroom), plus an "all lights off" command
- **Shutters**: up, down and stop, driven by a DC motor through an L298N H-bridge. Two infrared photoelectric sensors detect the end positions and stop the motor automatically
- **Automatic thermostat**: LM35 temperature sensor (10-sample average); heating below 19 °C, cooling above 23 °C
- **Water heater** with an automatic turn-off timer
- **Scenarios**: Away Mode (shutters down, lights off, thermostat, heating and cooling off) and Good Morning
- **Scheduling**: Good Morning runs at 07:00 using NTP time
- **Remote access** through ngrok; local control from iPhone via Apple Shortcuts

## Hardware

| Component | Role |
|---|---|
| ESP8266 | Microcontroller, Wi-Fi, web server |
| LM35 | Temperature sensor |
| 2x IR photoelectric sensors | Shutter end-position detection |
| L298N H-bridge | Motor driver |
| DC motor | Shutter movement |
| 2x PCF8574T | I2C I/O expanders (addresses 0x27 and 0x26) |
| LEDs and resistors | Room lighting |

## How it works

The ESP8266 joins a Wi-Fi network (in the original setup, the phone's 5G hotspot) and starts a web server on port 80. Opening its address in a browser loads the dashboard, which sends requests to the board and polls its state. Apple Shortcuts call the same endpoints. With ngrok, the local server is reachable from outside the network.

## Setup

1. Open `smart_home_esp8266.ino` in the Arduino IDE with the ESP8266 board package installed.
2. Replace `YOUR_WIFI_NAME` and `YOUR_WIFI_PASSWORD` with your own network details.
3. Upload to the board and open the Serial Monitor to read its IP address.
4. Visit that address from a device on the same network.

## Author

Maria Thanaselou. [LinkedIn](https://linkedin.com/in/maria-thanaselou)
