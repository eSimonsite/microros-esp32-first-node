#include <Arduino.h>
#include <micro_ros_platformio.h>
#include <rcl/rcl.h>
#include <rclc/rclc.h>
#include <rclc/executor.h>
#include <std_msgs/msg/int32.h>

rcl_publisher_t publicador;
std_msgs__msg__Int32 mensaje;
rclc_executor_t ejecutor;
rclc_support_t soporte;
rcl_allocator_t asignador;
rcl_node_t nodo;
rcl_timer_t temporizador;

#define COMPROBAR(x) { if ((x) != RCL_RET_OK) { while (true) { delay(100); } } }

void al_temporizador(rcl_timer_t *t, int64_t) {
  if (t != NULL) {
    COMPROBAR(rcl_publish(&publicador, &mensaje, NULL));
    mensaje.data++;
  }
}

void setup() {
  Serial.begin(115200);
  set_microros_serial_transports(Serial);
  delay(2000);

  asignador = rcl_get_default_allocator();
  COMPROBAR(rclc_support_init(&soporte, 0, NULL, &asignador));
  COMPROBAR(rclc_node_init_default(&nodo, "esp32_nodo", "", &soporte));
  COMPROBAR(rclc_publisher_init_default(&publicador, &nodo,
            ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Int32), "esp32/contador"));
  COMPROBAR(rclc_timer_init_default(&temporizador, &soporte, RCL_MS_TO_NS(1000), al_temporizador));
  COMPROBAR(rclc_executor_init(&ejecutor, &soporte.context, 1, &asignador));
  COMPROBAR(rclc_executor_add_timer(&ejecutor, &temporizador));
  mensaje.data = 0;
}

void loop() {
  rclc_executor_spin_some(&ejecutor, RCL_MS_TO_NS(100));
}
