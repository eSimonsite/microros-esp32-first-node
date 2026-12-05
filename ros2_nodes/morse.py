#!/usr/bin/env python3
"""Nodo mínimo de ROS 2: convierte un texto a código Morse y lo emite con el LED del ESP32 (micro-ROS).

Entrada : /morse/texto   (std_msgs/String)  texto a transmitir.
Salida  : /morse/codigo  (std_msgs/String)  el texto convertido a Morse (puntos y rayas).
          /esp32/led     (std_msgs/Bool)    el LED que escucha el ejemplo `led` del ESP32.

Temporización estándar (en unidades): punto 1, raya 3, pausa entre símbolos 1, entre letras 3, entre palabras 7.
La duración de la unidad se cambia con el parámetro `unidad` (segundos, 0,2 por defecto).

Uso:
    source /opt/ros/lyrical/setup.bash
    python3 morse.py                                            # o: python3 morse.py --ros-args -p unidad:=0.1
    ros2 topic pub --once /morse/texto std_msgs/msg/String "{data: 'SOS'}"
"""
import unicodedata

import rclpy
from rclpy.executors import ExternalShutdownException
from rclpy.node import Node
from std_msgs.msg import Bool, String

MORSE = {
    "A": ".-", "B": "-...", "C": "-.-.", "D": "-..", "E": ".", "F": "..-.", "G": "--.", "H": "....",
    "I": "..", "J": ".---", "K": "-.-", "L": ".-..", "M": "--", "N": "-.", "O": "---", "P": ".--.",
    "Q": "--.-", "R": ".-.", "S": "...", "T": "-", "U": "..-", "V": "...-", "W": ".--", "X": "-..-",
    "Y": "-.--", "Z": "--..",
    "0": "-----", "1": ".----", "2": "..---", "3": "...--", "4": "....-",
    "5": ".....", "6": "-....", "7": "--...", "8": "---..", "9": "----.",
    ".": ".-.-.-", ",": "--..--", "?": "..--..", "!": "-.-.--", "/": "-..-.", "-": "-....-",
}


def a_morse(texto):
    """'Hola mundo' -> '.... --- .-.. .- / -- ..- -. -.. ---' (las palabras se separan con ' / ')."""
    # quita acentos (á -> a); la ñ se transmite como n
    texto = unicodedata.normalize("NFD", texto.upper())
    texto = "".join(c for c in texto if unicodedata.category(c) != "Mn")
    palabras = []
    for palabra in texto.split():
        letras = [MORSE[c] for c in palabra if c in MORSE]  # los caracteres sin código se ignoran
        if letras:
            palabras.append(" ".join(letras))
    return " / ".join(palabras)


def a_unidades(codigo):
    """Convierte el Morse en una lista de unidades de tiempo: True = LED encendido, False = apagado."""
    unidades = []
    for palabra_i, palabra in enumerate(codigo.split(" / ")):
        if palabra_i:
            unidades += [False] * 7  # pausa entre palabras
        for letra_i, letra in enumerate(palabra.split()):
            if letra_i:
                unidades += [False] * 3  # pausa entre letras
            for simbolo_i, simbolo in enumerate(letra):
                if simbolo_i:
                    unidades += [False]  # pausa entre símbolos
                unidades += [True] * (1 if simbolo == "." else 3)
    return unidades


class Morse(Node):
    def __init__(self):
        super().__init__("morse")
        self.unidad = self.declare_parameter("unidad", 0.2).value
        self.pendientes = []  # unidades que faltan por emitir
        self.led = False
        self.pub_led = self.create_publisher(Bool, "/esp32/led", 10)
        self.pub_codigo = self.create_publisher(String, "/morse/codigo", 10)
        self.create_subscription(String, "/morse/texto", self.al_recibir, 10)
        self.create_timer(self.unidad, self.paso)
        self.get_logger().info("Esperando texto en /morse/texto")

    def al_recibir(self, msg):
        codigo = a_morse(msg.data)
        self.pub_codigo.publish(String(data=codigo))
        self.get_logger().info(f"'{msg.data}' -> {codigo}")
        self.pendientes += a_unidades(codigo) + [False] * 7  # si ya hay un mensaje en curso, este va a continuación

    def paso(self):
        encendido = self.pendientes.pop(0) if self.pendientes else False
        if encendido != self.led:  # solo se publica cuando cambia
            self.led = encendido
            self.pub_led.publish(Bool(data=encendido))


def main():
    rclpy.init()
    nodo = Morse()
    try:
        rclpy.spin(nodo)
    except (KeyboardInterrupt, ExternalShutdownException):
        pass
    except Exception:
        if rclpy.ok():  # en algunas versiones, el cierre por Ctrl+C lanza un error de rcl; no es un fallo real
            raise
    nodo.destroy_node()
    rclpy.try_shutdown()


if __name__ == "__main__":
    main()
