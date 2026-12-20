# ESP32-Lab

A collection of ESP32 experiments and projects, including data logging to ThingSpeak over Wi-Fi.

## Prerequisites

* An ESP32 development board
* [Arduino IDE](https://www.arduino.cc/en/software) or PlatformIO with ESP32 board support installed
* A Wi-Fi network (2.4 GHz)
* A [ThingSpeak](https://thingspeak.com/) account and API key

## Configuration (`secrets.h`)

To keep personal credentials (Wi-Fi name, password, and API keys) out of version control, this project uses a separate `secrets.h` file that is not included in the repository.

1. In your project folder (in the same directory as your `.ino` sketch), create a new file named `secrets.h`.
2. Copy and paste the following template into `secrets.h`:

```cpp
#ifndef SECRETS_H
#define SECRETS_H

const char* ssid = "ssid";
const char* pass = "pass";
#define apikey "myapikey"

const char* server = "https://api.thingspeak.com/update?api_key=" apikey;

#endif
```

3. Replace the placeholder values with your own details:
   * `"ssid"` — Your Wi-Fi network name
   * `"pass"` — Your Wi-Fi password
   * `"myapikey"` — Your ThingSpeak Write API key

> **Security Note:** Make sure `secrets.h` is listed in your `.gitignore` file so you do not accidentally commit your personal credentials to GitHub.

## Usage

1. Clone this repository:
   ```bash
   git clone https://github.com/priyanshu-2k6/ESP32-Lab.git
   ```
2. Create and configure your `secrets.h` file as described above.
3. Open the project sketch in the Arduino IDE (or PlatformIO).
4. Select your ESP32 board and the correct COM port.
5. Click **Upload** to flash the code to your ESP32.