#!/usr/bin/env bash
# Runs the serial throughput experiment: uploads the firmware at each baud rate,
# starts the agent at that speed and records the results with measurement/medida.py.
# The serial port must be free (close any other agent first). Needs PlatformIO and Docker.
# Usage: measurement/run.sh [baud rates...]   (default: 115200 921600)
set -uo pipefail
cd "$(dirname "$0")/.."
BAUDS=("$@"); [ ${#BAUDS[@]} -eq 0 ] && BAUDS=(115200 921600)
PORT="${PORT:-/dev/ttyUSB0}"
OUT="measurement/results_$(date +%Y%m%d-%H%M).csv"
for b in "${BAUDS[@]}"; do
  echo "================ $b baud ================"
  docker rm -f microros-agent >/dev/null 2>&1
  pio run -e "medida_$b" -t upload --upload-port "$PORT" >/dev/null || { echo "Upload failed at $b baud"; continue; }
  docker run -d --rm --name microros-agent --net=host --device "$PORT" \
    microros/micro-ros-agent:jazzy serial --dev "$PORT" -b "$b" >/dev/null
  sleep 3
  docker run --rm --net=host -v "$PWD/measurement":/data ros:jazzy \
    bash -c "source /opt/ros/jazzy/setup.bash && python3 /data/medida.py --baud $b --salida /data/$(basename "$OUT")"
  docker stop microros-agent >/dev/null 2>&1
done
echo "Results in $OUT"
