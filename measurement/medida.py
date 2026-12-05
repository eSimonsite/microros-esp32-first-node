#!/usr/bin/env python3
"""Lado PC del experimento: manda la configuración al ESP32, recoge los mensajes y mide pérdidas y regularidad.
Se ejecuta dentro de un contenedor ros:jazzy (ver correr.sh). Salida: líneas CSV.
Ojo: rclpy en Python puede ser el cuello de botella a 1-2 kHz; las pérdidas en el PC se distinguen
de las del enlace comparando 'recibidos' con 'enviados' (lo que dice el ESP32 en /fin)."""
import argparse, csv, statistics, sys, time
import rclpy
from rclpy.node import Node
from rclpy.qos import QoSProfile, ReliabilityPolicy, HistoryPolicy
from std_msgs.msg import Float32MultiArray, Int32MultiArray

ap = argparse.ArgumentParser()
ap.add_argument("--baud", type=int, required=True)
ap.add_argument("--frecuencias", default="50,100,250,500,1000,2000")
ap.add_argument("--floats", default="4,16,32")
ap.add_argument("--modos", default="0,1")
ap.add_argument("--duracion", type=int, default=5)
ap.add_argument("--salida", default="/datos/resultados.csv")
a = ap.parse_args()

rclpy.init()
nodo = Node("medida_pc")
q_fiable = QoSProfile(reliability=ReliabilityPolicy.RELIABLE, history=HistoryPolicy.KEEP_LAST, depth=1000)
q_rapido = QoSProfile(reliability=ReliabilityPolicy.BEST_EFFORT, history=HistoryPolicy.KEEP_LAST, depth=1000)
q_cfg = QoSProfile(reliability=ReliabilityPolicy.RELIABLE, history=HistoryPolicy.KEEP_LAST, depth=10)

llegadas = []      # (t_ns, seq)
fin_msg = {}
def al_dato(m):
    llegadas.append((time.monotonic_ns(), int(m.data[0])))
def al_fin(m):
    fin_msg["d"] = list(m.data)

nodo.create_subscription(Float32MultiArray, "esp32/medida/fiable", al_dato, q_fiable)
nodo.create_subscription(Float32MultiArray, "esp32/medida/best_effort", al_dato, q_rapido)
nodo.create_subscription(Int32MultiArray, "esp32/medida/fin", al_fin, q_cfg)
pub = nodo.create_publisher(Int32MultiArray, "esp32/medida/config", q_cfg)

def girar(seg):
    fin = time.monotonic() + seg
    while time.monotonic() < fin:
        rclpy.spin_once(nodo, timeout_sec=0.01)

print("Esperando al ESP32 (suscriptor de /esp32/medida/config)...", flush=True)
t0 = time.monotonic()
while pub.get_subscription_count() == 0 and time.monotonic() - t0 < 40:
    girar(0.2)
if pub.get_subscription_count() == 0:
    sys.exit("El ESP32 no ha conectado con el agente.")
girar(1.0)

cab = ["baud", "frecuencia_hz", "floats", "bytes_datos", "modo", "enviados", "previstos", "recibidos", "perdidos_pct",
       "tasa_real_hz", "jitter_ms_std", "intervalo_max_ms", "pub_medio_us", "pub_max_us", "ranuras_perdidas", "errores_pub"]
nuevo = True
try:
    open(a.salida).close(); nuevo = False
except FileNotFoundError:
    pass
f = open(a.salida, "a", newline="")
w = csv.writer(f)
if nuevo:
    w.writerow(cab)

for modo in [int(x) for x in a.modos.split(",")]:
    for nf in [int(x) for x in a.floats.split(",")]:
        for hz in [int(x) for x in a.frecuencias.split(",")]:
            llegadas.clear(); fin_msg.clear()
            msg = Int32MultiArray(); msg.data = [hz, nf, a.duracion, modo]
            pub.publish(msg)
            limite = time.monotonic() + a.duracion + 8
            while "d" not in fin_msg and time.monotonic() < limite:
                rclpy.spin_once(nodo, timeout_sec=0.01)
            girar(0.5)
            if "d" not in fin_msg:
                print(f"[{a.baud} baud, {hz} Hz, {nf} floats, modo {modo}] sin respuesta final: enlace saturado o sesión perdida", flush=True)
                w.writerow([a.baud, hz, nf, nf * 4, modo, "", hz * a.duracion, len(llegadas), "", "", "", "", "", "", "", "SIN_FIN"]); f.flush()
                girar(3)
                continue
            env, prev, dur_ms, pm, px, perd, err = fin_msg["d"]
            seqs = sorted({s for _, s in llegadas})
            rec = len(seqs)
            ts = [t for t, _ in sorted(llegadas)]
            iv = [(b - a_) / 1e6 for a_, b in zip(ts, ts[1:])]
            jit = statistics.pstdev(iv) if len(iv) > 2 else 0.0
            tasa = rec / (dur_ms / 1000) if dur_ms else 0
            per = 100.0 * (1 - rec / env) if env else 100.0
            fila = [a.baud, hz, nf, nf * 4, modo, env, prev, rec, round(per, 1), round(tasa, 1), round(jit, 2),
                    round(max(iv), 1) if iv else 0, pm, px, perd, err]
            w.writerow(fila); f.flush()
            print(f"[{a.baud} baud | {hz:>4} Hz | {nf*4:>3} B | {'best_effort' if modo else 'fiable':11}] enviados {env:>5}/{prev:<5} recibidos {rec:>5} "
                  f"pérdida {per:5.1f} % | publicar medio {pm} us, máx {px} us | jitter {jit:.2f} ms", flush=True)
            girar(1.0)
rclpy.shutdown()
