#include <Arduino.h>
#include <micro_ros_platformio.h>
#include <rcl/rcl.h>
#include <rclc/rclc.h>
#include <rclc/executor.h>
#include <std_msgs/msg/bool.h>

#define PIN_LED 17   // pin 17 → resistencia de 220 Ω → LED (pata larga) → GND (pata corta)

rcl_subscription_t suscriptor;
std_msgs__msg__Bool mensaje;
rclc_executor_t ejecutor;
rclc_support_t soporte;
rcl_allocator_t asignador;
rcl_node_t nodo;

#define COMPROBAR(x) { if ((x) != RCL_RET_OK) { while (true) { delay(100); } } }

void al_recibir(const void *entrada) {
  const std_msgs__msg__Bool *m = (const std_msgs__msg__Bool *)entrada;
  digitalWrite(PIN_LED, m->data ? HIGH : LOW);
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  Serial.begin(115200);
  set_microros_serial_transports(Serial);
  delay(2000);

  asignador = rcl_get_default_allocator();
  COMPROBAR(rclc_support_init(&soporte, 0, NULL, &asignador));
  COMPROBAR(rclc_node_init_default(&nodo, "esp32_led", "", &soporte));
  COMPROBAR(rclc_subscription_init_default(&suscriptor, &nodo,
            ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Bool), "esp32/led"));
  COMPROBAR(rclc_executor_init(&ejecutor, &soporte.context, 1, &asignador));
  COMPROBAR(rclc_executor_add_subscription(&ejecutor, &suscriptor, &mensaje, &al_recibir, ON_NEW_DATA));
}

void loop() {
  rclc_executor_spin_some(&ejecutor, RCL_MS_TO_NS(100));
}
