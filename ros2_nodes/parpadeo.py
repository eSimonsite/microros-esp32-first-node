#!/usr/bin/env python3
"""Nodo mínimo de ROS 2: hace parpadear el LED del ESP32 (micro-ROS) a la frecuencia que le llegue por un tema.

Entrada : /led/frecuencia  (std_msgs/Int32)  frecuencia de parpadeo en Hz. 0 apaga el LED.
Salida  : /esp32/led       (std_msgs/Bool)   el tema que escucha el ejemplo `led` del ESP32.

Uso:
    source /opt/ros/lyrical/setup.bash          # o la distribución que uses
    python3 parpadeo.py
    ros2 topic pub --once /led/frecuencia std_msgs/msg/Int32 "{data: 2}"    # 2 parpadeos por segundo
"""
import rclpy
from rclpy.executors import ExternalShutdownException
from rclpy.node import Node
from std_msgs.msg import Bool, Int32

FRECUENCIA_MAXIMA = 20  # Hz: por encima, el enlace serie y el LED dejan de tener sentido


class Parpadeo(Node):
    def __init__(self):
        super().__init__("parpadeo")
        self.led = False
        self.temporizador = None
        self.pub = self.create_publisher(Bool, "/esp32/led", 10)
        self.create_subscription(Int32, "/led/frecuencia", self.al_recibir, 10)
        self.get_logger().info("Esperando frecuencias en /led/frecuencia (Hz)")

    def al_recibir(self, msg):
        hz = max(0, min(msg.data, FRECUENCIA_MAXIMA))
        if self.temporizador:
            self.destroy_timer(self.temporizador)
            self.temporizador = None
        if hz == 0:
            self.publicar(False)
            self.get_logger().info("LED apagado")
            return
        # un parpadeo completo son dos cambios (encender y apagar)
        self.temporizador = self.create_timer(1.0 / (2 * hz), self.cambiar)
        self.get_logger().info(f"Parpadeando a {hz} Hz")

    def cambiar(self):
        self.publicar(not self.led)

    def publicar(self, encendido):
        self.led = encendido
        self.pub.publish(Bool(data=encendido))


def main():
    rclpy.init()
    nodo = Parpadeo()
    try:
        rclpy.spin(nodo)
    except (KeyboardInterrupt, ExternalShutdownException):
        pass  # Ctrl+C: el LED se queda como estaba; para apagarlo, publica 0 en /led/frecuencia
    except Exception:
        if rclpy.ok():  # en algunas versiones, el cierre por Ctrl+C lanza un error de rcl; no es un fallo real
            raise
    nodo.destroy_node()
    rclpy.try_shutdown()


if __name__ == "__main__":
    main()
