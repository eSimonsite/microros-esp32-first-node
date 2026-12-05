// Experimento de medida: ¿hasta qué frecuencia y tamaño de mensaje aguanta micro-ROS por serie?
// El PC manda una configuración a /esp32/medida/config (Int32MultiArray: [frecuencia_hz, n_floats, duracion_s, modo]).
// El ESP32 publica durante duracion_s en /esp32/medida/fiable (modo 0) o /esp32/medida/best_effort (modo 1)
// un Float32MultiArray: data[0] = nº de secuencia, data[1] = microsegundos desde el inicio, el resto simula encoders.
// Al terminar publica /esp32/medida/fin con las estadísticas del lado del ESP32:
//   [enviados, previstos, duracion_ms, media_publicar_us, max_publicar_us, ranuras_perdidas, errores_publicar]
// "publicar_us" es lo que tarda rcl_publish: es el tiempo que se le roba a tu bucle de control.
#include <Arduino.h>
#include <micro_ros_platformio.h>
#include <rcl/rcl.h>
#include <rclc/rclc.h>
#include <rclc/executor.h>
#include <rmw_microros/rmw_microros.h>
#include <std_msgs/msg/float32_multi_array.h>
#include <std_msgs/msg/int32_multi_array.h>

#ifndef BAUDIOS
#define BAUDIOS 115200
#endif
#define MAX_FLOATS 64

rcl_publisher_t pub_fiable, pub_rapido, pub_fin;
rcl_subscription_t sub_config;
std_msgs__msg__Float32MultiArray datos;
std_msgs__msg__Int32MultiArray config, fin;
float buf_datos[MAX_FLOATS];
int32_t buf_config[8], buf_fin[8];
rclc_executor_t ejecutor;
rclc_support_t soporte;
rcl_allocator_t asignador;
rcl_node_t nodo;

enum Estado { ESPERANDO_AGENTE, AGENTE_DISPONIBLE, AGENTE_CONECTADO, AGENTE_PERDIDO };
Estado estado = ESPERANDO_AGENTE;
#define CADA_MS(MS, ACCION) do { static uint32_t ultima = 0; if (millis() - ultima >= (MS)) { ultima = millis(); ACCION; } } while (0)

// Estado de la prueba
volatile bool nueva_config = false;
bool activa = false;
int32_t p_frecuencia, p_floats, p_duracion, p_modo;
uint32_t periodo_us, t_inicio, t_siguiente, t_ultimo_spin;
uint32_t enviados, previstos, perdidas, errores, max_pub_us;
uint64_t suma_pub_us;

void al_recibir_config(const void *entrada) {
  const std_msgs__msg__Int32MultiArray *m = (const std_msgs__msg__Int32MultiArray *)entrada;
  if (m->data.size >= 4 && !activa) {
    p_frecuencia = m->data.data[0];
    p_floats = constrain(m->data.data[1], 2, MAX_FLOATS);
    p_duracion = m->data.data[2];
    p_modo = m->data.data[3];
    nueva_config = (p_frecuencia > 0 && p_duracion > 0);
  }
}

void iniciar_prueba() {
  periodo_us = 1000000UL / p_frecuencia;
  previstos = (uint32_t)p_frecuencia * p_duracion;
  enviados = perdidas = errores = max_pub_us = 0;
  suma_pub_us = 0;
  datos.data.size = p_floats;
  for (int i = 2; i < MAX_FLOATS; i++) buf_datos[i] = 0.001f * i;
  t_inicio = micros();
  t_siguiente = t_inicio;
  t_ultimo_spin = millis();
  activa = true;
  nueva_config = false;
}

void terminar_prueba() {
  activa = false;
  uint32_t dur_ms = (micros() - t_inicio) / 1000;
  fin.data.size = 7;
  buf_fin[0] = enviados;
  buf_fin[1] = previstos;
  buf_fin[2] = dur_ms;
  buf_fin[3] = enviados ? (int32_t)(suma_pub_us / enviados) : 0;
  buf_fin[4] = max_pub_us;
  buf_fin[5] = perdidas;
  buf_fin[6] = errores;
  for (int i = 0; i < 3; i++) {  // varias veces: el enlace puede venir saturado
    rcl_publish(&pub_fin, &fin, NULL);
    delay(150);
  }
}

void paso_prueba() {
  uint32_t ahora = micros();
  if (ahora - t_inicio >= (uint32_t)p_duracion * 1000000UL) { terminar_prueba(); return; }
  if ((int32_t)(ahora - t_siguiente) >= 0) {
    if ((int32_t)(ahora - t_siguiente) > (int32_t)periodo_us) { perdidas++; t_siguiente = ahora; }  // llegamos tarde: ranura saltada
    buf_datos[0] = (float)enviados;
    buf_datos[1] = (float)(ahora - t_inicio);
    uint32_t a = micros();
    rcl_ret_t rc = rcl_publish(p_modo ? &pub_rapido : &pub_fiable, &datos, NULL);
    uint32_t dt = micros() - a;
    if (rc != RCL_RET_OK) errores++;
    enviados++;
    suma_pub_us += dt;
    if (dt > max_pub_us) max_pub_us = dt;
    t_siguiente += periodo_us;
  }
  if (millis() - t_ultimo_spin >= 20) { t_ultimo_spin = millis(); rclc_executor_spin_some(&ejecutor, 0); }
}

bool crear_entidades() {
  asignador = rcl_get_default_allocator();
  if (rclc_support_init(&soporte, 0, NULL, &asignador) != RCL_RET_OK) return false;
  if (rclc_node_init_default(&nodo, "esp32_medida", "", &soporte) != RCL_RET_OK) return false;
  auto tipo_f = ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Float32MultiArray);
  auto tipo_i = ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Int32MultiArray);
  if (rclc_publisher_init_default(&pub_fiable, &nodo, tipo_f, "esp32/medida/fiable") != RCL_RET_OK) return false;
  if (rclc_publisher_init_best_effort(&pub_rapido, &nodo, tipo_f, "esp32/medida/best_effort") != RCL_RET_OK) return false;
  if (rclc_publisher_init_default(&pub_fin, &nodo, tipo_i, "esp32/medida/fin") != RCL_RET_OK) return false;
  if (rclc_subscription_init_default(&sub_config, &nodo, tipo_i, "esp32/medida/config") != RCL_RET_OK) return false;
  if (rclc_executor_init(&ejecutor, &soporte.context, 1, &asignador) != RCL_RET_OK) return false;
  if (rclc_executor_add_subscription(&ejecutor, &sub_config, &config, &al_recibir_config, ON_NEW_DATA) != RCL_RET_OK) return false;
  return true;
}

void destruir_entidades() {
  rmw_context_t *contexto = rcl_context_get_rmw_context(&soporte.context);
  (void)rmw_uros_set_context_entity_destroy_session_timeout(contexto, 0);
  rcl_publisher_fini(&pub_fiable, &nodo);
  rcl_publisher_fini(&pub_rapido, &nodo);
  rcl_publisher_fini(&pub_fin, &nodo);
  rcl_subscription_fini(&sub_config, &nodo);
  rclc_executor_fini(&ejecutor);
  rcl_node_fini(&nodo);
  rclc_support_fini(&soporte);
}

void setup() {
  Serial.begin(BAUDIOS);
  set_microros_serial_transports(Serial);
  // Memoria estática para los mensajes con secuencias (sin malloc)
  datos.data.data = buf_datos; datos.data.size = MAX_FLOATS; datos.data.capacity = MAX_FLOATS;
  datos.layout.dim.data = NULL; datos.layout.dim.size = 0; datos.layout.dim.capacity = 0; datos.layout.data_offset = 0;
  config.data.data = buf_config; config.data.size = 0; config.data.capacity = 8;
  config.layout.dim.data = NULL; config.layout.dim.size = 0; config.layout.dim.capacity = 0;
  fin.data.data = buf_fin; fin.data.size = 7; fin.data.capacity = 8;
  fin.layout.dim.data = NULL; fin.layout.dim.size = 0; fin.layout.dim.capacity = 0; fin.layout.data_offset = 0;
}

void loop() {
  switch (estado) {
    case ESPERANDO_AGENTE:
      CADA_MS(500, estado = (rmw_uros_ping_agent(100, 1) == RMW_RET_OK) ? AGENTE_DISPONIBLE : ESPERANDO_AGENTE);
      break;
    case AGENTE_DISPONIBLE:
      estado = crear_entidades() ? AGENTE_CONECTADO : ESPERANDO_AGENTE;
      if (estado == ESPERANDO_AGENTE) destruir_entidades();
      break;
    case AGENTE_CONECTADO:
      if (activa) {
        paso_prueba();
      } else {
        CADA_MS(200, estado = (rmw_uros_ping_agent(100, 1) == RMW_RET_OK) ? AGENTE_CONECTADO : AGENTE_PERDIDO);
        if (estado == AGENTE_CONECTADO) rclc_executor_spin_some(&ejecutor, RCL_MS_TO_NS(10));
        if (nueva_config) iniciar_prueba();
      }
      break;
    case AGENTE_PERDIDO:
      activa = false;
      destruir_entidades();
      estado = ESPERANDO_AGENTE;
      break;
  }
}
