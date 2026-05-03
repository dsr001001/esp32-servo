#!/usr/bin/env python3
"""
WebSocket server — receives real-time servo telemetry from ESP32,
detects sweep anomalies via adaptive baseline, sends pause commands back.

Run with: python3 ws_server.py
"""

import asyncio
import websockets
import json
from collections import deque
from datetime import datetime

PORT           = 8765
WARMUP_MSGS    = 40          # messages to collect before enabling detection
WINDOW         = 20          # rolling window for anomaly detection
SLOW_FACTOR    = 1.8         # flag if interval > baseline_mean * SLOW_FACTOR
ANOMALY_NEEDED = 14          # flagged intervals out of WINDOW to trigger pause
PAUSE_MS       = 4000        # how long to pause the servo (ms)

connected = None

async def send_cmd(msg: dict):
    if connected:
        await connected.send(json.dumps(msg))
        print(f"  --> sent: {msg}")

async def handler(ws):
    global connected
    connected = ws
    print(f"\n[{now()}] ESP32 connected from {ws.remote_address[0]}")
    print(f"{'TIME':>8}  {'CYC':>4}  {'POS':>5}  {'STATE':<11}  {'INTV':>8}  {'NOTE'}")
    print("-" * 65)

    intervals    = deque(maxlen=WINDOW)
    warmup       = deque(maxlen=WARMUP_MSGS)
    baseline     = None
    last_t       = None
    anomaly_ct   = 0
    server_paused = False  # server's view of whether it sent a pause
    last_state   = None

    try:
        async for raw in ws:
            t    = asyncio.get_event_loop().time()
            data = json.loads(raw)

            pos   = data.get("pos",   "?")
            state = data.get("state", "?")
            cycle = data.get("cycle", 0)

            # detect when ESP32 auto-resumed (state changed away from paused)
            if server_paused and state != "paused":
                server_paused = False
                anomaly_ct    = 0
                intervals.clear()

            # --- interval timing ---
            interval_ms = None
            note = ""
            if last_t is not None:
                interval_ms = (t - last_t) * 1000

                if baseline is None:
                    warmup.append(interval_ms)
                    if len(warmup) >= WARMUP_MSGS:
                        baseline = sum(warmup) / len(warmup)
                        print(f"  [baseline established: {baseline:.1f} ms avg interval]")
                else:
                    intervals.append(interval_ms)
                    if interval_ms > baseline * SLOW_FACTOR:
                        anomaly_ct += 1
                        note = "<< SLOW"
                    else:
                        anomaly_ct = max(0, anomaly_ct - 1)  # decay

            last_t     = t
            last_state = state

            # --- detection ---
            status = "paused" if server_paused else ("warmup" if baseline is None else "ok")

            if (not server_paused
                    and baseline is not None
                    and state not in ("paused", "hold")
                    and anomaly_ct >= ANOMALY_NEEDED):
                status        = "ANOMALY -> pausing"
                server_paused = True
                anomaly_ct    = 0
                await send_cmd({"cmd": "pause", "ms": PAUSE_MS})

            iv = f"{interval_ms:6.1f}ms" if interval_ms is not None else "       -"
            print(f"[{now()}]  {cycle:>4}  {str(pos)+'°':>5}  {state:<11}  {iv}  {note:<8} {status}")

    except websockets.exceptions.ConnectionClosed:
        pass
    finally:
        connected = None
        print(f"\n[{now()}] ESP32 disconnected")

def now():
    return datetime.now().strftime("%H:%M:%S")

async def main():
    print(f"WebSocket server on ws://0.0.0.0:{PORT}")
    print("Waiting for ESP32...\n")
    async with websockets.serve(handler, "0.0.0.0", PORT):
        await asyncio.Future()

asyncio.run(main())
