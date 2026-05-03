#!/usr/bin/env python3
"""
Receives periodic JSON telemetry POSTed by the ESP32.
Run with: python3 server.py
"""

from flask import Flask, request, jsonify
from datetime import datetime

app = Flask(__name__)

@app.route("/telemetry", methods=["POST"])
def telemetry():
    data = request.get_json(silent=True) or {}
    ts   = datetime.now().strftime("%H:%M:%S")
    print(f"[{ts}]  "
          f"cycle={data.get('cycle','?'):>5}  "
          f"pos={data.get('pos','?'):>3}°  "
          f"uptime={data.get('uptime_s','?'):>5}s  "
          f"rssi={data.get('rssi','?'):>4} dBm  "
          f"heap={data.get('heap','?'):>6} B")
    return jsonify(ok=True), 200

if __name__ == "__main__":
    print("ESP32 telemetry server listening on 0.0.0.0:5000")
    print("Waiting for data...\n")
    app.run(host="0.0.0.0", port=5000, debug=False)
