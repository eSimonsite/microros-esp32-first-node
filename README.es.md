# micro-ROS con ESP32: tu primer nodo de ROS 2

[English](README.md) | **Español**

Ejemplos pequeños y probados para convertir un **ESP32** en un nodo de ROS 2 con **micro-ROS** por cable USB, compilados con **PlatformIO**.

- `contador`: publica un contador cada segundo en `/esp32/contador` (`std_msgs/Int32`).
- `led`: enciende y apaga un LED desde `/esp32/led` (`std_msgs/Bool`).
- `contador_rec` y `led_rec`: los mismos dos ejemplos, pero **vuelven a conectar solos** si el agente se para o arranca después que la placa.
- `ros2_nodes/`: dos nodos de Python en el PC que manejan el LED: uno lo hace parpadear a la frecuencia que le pidas y otro emite Morse.
- `measurement/`: a qué frecuencia puede publicar un ESP32 por serie, con los resultados sin procesar.

## Con qué se ha probado

Probado con hardware real el **5 de diciembre de 2026**:
- una placa ESP32-D0WDQ6 con chip USB-serie CP2102;
- Ubuntu 26.04;
- el agente de micro-ROS `jazzy` en Docker;
- ROS 2 Jazzy y Lyrical en el PC.

| Qué | Resultado |
|---|---|
| `contador`, `led`, `contador_rec`, `led_rec` | Funcionan |
| `parpadeo.py` y `morse.py` | Funcionan |
| `espressif32@6.5.0` + `micro_ros_platformio` oficial | Funciona (es la que se usa aquí) |
| `espressif32` 8.0.0 / 9.0.0 + librería oficial | No compila ([issue #194](https://github.com/micro-ROS/micro_ros_platformio/issues/194)) |
| `espressif32` 9.0.0 + [fork de hippo5329](https://github.com/hippo5329/micro_ros_platformio) | Funciona con Jazzy y Lyrical |

## Inicio rápido

Necesitas ROS 2, Docker, VS Code con PlatformIO, un ESP32 y un cable USB **de datos**. Para el LED, además, un LED y una resistencia de 220 Ω. Conexión: GPIO 17 → resistencia → pata larga del LED → pata corta del LED → GND.

1. Compila y carga un ejemplo. Usa una terminal **sin ROS 2 cargado**:

   ```bash
   pio run -e contador -t upload
   ```

2. Arranca el agente en el PC:

   ```bash
   docker run -it --rm --net=host --device /dev/ttyUSB0 \
     microros/micro-ros-agent:jazzy serial --dev /dev/ttyUSB0 -b 115200
   ```

   Si no ves `session established`, pulsa el botón **EN** de la placa. Las versiones `_rec` no lo necesitan.

3. En otra terminal con ROS 2:

   ```bash
   ros2 topic echo /esp32/contador
   ```

   Para el LED, carga `led` (o `led_rec`) y ejecuta:

   ```bash
   ros2 topic pub --once /esp32/led std_msgs/msg/Bool "{data: true}"
   ```

## Nodos de Python (`ros2_nodes/`)

Los dos hablan con el firmware `led` / `led_rec`.

```bash
python3 ros2_nodes/parpadeo.py
ros2 topic pub --once /led/frecuencia std_msgs/msg/Int32 "{data: 2}"    # parpadea a 2 Hz

python3 ros2_nodes/morse.py
ros2 topic pub --once /morse/texto std_msgs/msg/String "{data: 'SOS'}"  # SOS en Morse
```

## Problemas típicos

| Lo que ves | Solución |
|---|---|
| `TypeError: sequence item 0: expected str instance, list found` o no encuentra `sdkconfig.h` | Usa `platform = espressif32@6.5.0` y borra la carpeta `.pio` |
| `No 'rosidl_typesupport_cpp' found` | ROS 2 está en tu `PATH`: compila desde una terminal sin `source /opt/ros/...` |
| `Permission denied: /dev/ttyUSB0` | `sudo usermod -aG dialout $USER` y cierra la sesión |
| No aparece `session established` | La placa arrancó antes que el agente: pulsa EN o usa el firmware `_rec` |
| `Serial.print` rompe la conexión | micro-ROS usa `Serial`: publica la depuración como un tema |

## Velocidad por serie (`measurement/`)

Son las frecuencias más altas que alcanzó la placa de verdad, medidas en octubre de 2026. Cada celda es una sola prueba con una placa y un cable, así que tómalas solo como referencia.

| Baudios | QoS | 16 bytes | 64 bytes | 128 bytes |
|---|---|---|---|---|
| 115200 | fiable | 136 Hz | 86 Hz | 58 Hz |
| 115200 | best-effort | 245 Hz | 121 Hz | 72 Hz |
| 921600 | fiable | 500 Hz | 400 Hz | 320 Hz |
| 921600 | best-effort | ~2000 Hz | ~965 Hz | 577 Hz |

Datos sin procesar: `measurement/results_2026-10-30.csv`. Para repetirlo, ejecuta `measurement/run.sh`. Carga el firmware a cada velocidad y necesita Docker y el puerto serie libre.

## Más

Guía paso a paso con esquemas y salidas reales de la terminal: [micro-ROS con ESP32: tu primer nodo de ROS 2](https://esimonsite.com/articulos/microros-esp32-primer-nodo/). También está en vídeo [en YouTube](https://www.youtube.com/watch?v=WVBS9XcvICQ).

---

Licencia MIT · [eSimon](https://esimonsite.com)
