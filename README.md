# micro-ROS on ESP32: your first ROS 2 node

**English** | [Español](README.es.md)

Small, tested examples to turn an **ESP32** into a ROS 2 node with **micro-ROS** over a USB cable, built with **PlatformIO**.

- `contador`: publishes a counter every second on `/esp32/contador` (`std_msgs/Int32`).
- `led`: turns an LED on and off from `/esp32/led` (`std_msgs/Bool`).
- `contador_rec` and `led_rec`: the same two examples, but they **reconnect by themselves** if the agent stops or starts after the board.
- `ros2_nodes/`: two Python nodes on the PC that drive the LED: blinking at a given frequency, and Morse code.
- `measurement/`: how fast an ESP32 can publish over serial, with the raw results.

Code comments are in Spanish; names and topics are short and easy to follow.

## Tested with

Tested on real hardware on **5 December 2026**:
- an ESP32-D0WDQ6 board with a CP2102 USB-serial chip;
- Ubuntu 26.04;
- the micro-ROS agent `jazzy` in Docker;
- ROS 2 Jazzy and Lyrical on the PC.

| What | Result |
|---|---|
| `contador`, `led`, `contador_rec`, `led_rec` | Work |
| `parpadeo.py` and `morse.py` | Work |
| `espressif32@6.5.0` + official `micro_ros_platformio` | Works (used here) |
| `espressif32` 8.0.0 / 9.0.0 + official library | Does not build ([issue #194](https://github.com/micro-ROS/micro_ros_platformio/issues/194)) |
| `espressif32` 9.0.0 + [hippo5329's fork](https://github.com/hippo5329/micro_ros_platformio) | Works with Jazzy and Lyrical |

## Quick start

You need ROS 2, Docker, VS Code with PlatformIO, an ESP32 and a USB **data** cable. For the LED you also need an LED and a 220 Ω resistor. Wire them like this: GPIO 17 → resistor → LED long leg → LED short leg → GND.

1. Build and upload one example. Use a terminal **without ROS 2 sourced**:

   ```bash
   pio run -e contador -t upload
   ```

2. Start the agent on the PC:

   ```bash
   docker run -it --rm --net=host --device /dev/ttyUSB0 \
     microros/micro-ros-agent:jazzy serial --dev /dev/ttyUSB0 -b 115200
   ```

   If you don't see `session established`, press the **EN** button on the board. The `_rec` versions don't need this.

3. In another terminal with ROS 2:

   ```bash
   ros2 topic echo /esp32/contador
   ```

   For the LED, upload `led` (or `led_rec`) and run:

   ```bash
   ros2 topic pub --once /esp32/led std_msgs/msg/Bool "{data: true}"
   ```

## Python nodes (`ros2_nodes/`)

Both nodes talk to the `led` / `led_rec` firmware.

```bash
python3 ros2_nodes/parpadeo.py
ros2 topic pub --once /led/frecuencia std_msgs/msg/Int32 "{data: 2}"    # blink at 2 Hz

python3 ros2_nodes/morse.py
ros2 topic pub --once /morse/texto std_msgs/msg/String "{data: 'SOS'}"  # SOS in Morse
```

## Common problems

| You see | Fix |
|---|---|
| `TypeError: sequence item 0: expected str instance, list found` or `sdkconfig.h` not found | Use `platform = espressif32@6.5.0` and delete `.pio` |
| `No 'rosidl_typesupport_cpp' found` | ROS 2 is in your `PATH`: build from a terminal without `source /opt/ros/...` |
| `Permission denied: /dev/ttyUSB0` | `sudo usermod -aG dialout $USER`, then log out and in |
| No `session established` | The board started before the agent: press EN, or use the `_rec` firmware |
| `Serial.print` breaks the connection | micro-ROS uses `Serial`: publish your debug data as a topic instead |

## Serial throughput (`measurement/`)

These are the highest rates the board actually reached, measured in October 2026. Each cell is one run on one board with one cable, so use them as a reference only.

| Baud | QoS | 16 bytes | 64 bytes | 128 bytes |
|---|---|---|---|---|
| 115200 | reliable | 136 Hz | 86 Hz | 58 Hz |
| 115200 | best-effort | 245 Hz | 121 Hz | 72 Hz |
| 921600 | reliable | 500 Hz | 400 Hz | 320 Hz |
| 921600 | best-effort | ~2000 Hz | ~965 Hz | 577 Hz |

Raw data: `measurement/results_2026-10-30.csv`. To repeat it, run `measurement/run.sh`. It uploads the firmware at each baud rate and needs Docker and a free serial port.

## More

There is a step-by-step guide in Spanish, with diagrams and real terminal output: [micro-ROS con ESP32: tu primer nodo de ROS 2](https://esimonsite.com/articulos/microros-esp32-primer-nodo/). The video version is [on YouTube](https://www.youtube.com/watch?v=WVBS9XcvICQ).

---

MIT License · [eSimon](https://esimonsite.com)
