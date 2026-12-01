#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""I-04 (TULPAR-131): relay a TCP viewer to the local display bridge socket.

The display bridge (module/sim) listens on a local stream socket inside the simulation host. A
viewer on another host (the Windows SIMDIS viewer) connects over TCP; for each viewer this relay
opens one connection to the bridge and copies the display frames to the viewer. When the viewer
goes away, the relay closes its bridge connection, so the bridge sees the cut. The relay carries
the bridge's display frames only (RSD-SIM-03c).

Usage: i04_relay.py BRIDGE_SOCKET PORT
"""
import socket
import sys
import threading


def watch_viewer(viewer, bridge):
    """Close the bridge side as soon as the viewer closes or fails."""
    try:
        while viewer.recv(4096):
            pass
    except OSError:
        pass
    try:
        bridge.shutdown(socket.SHUT_RDWR)
    except OSError:
        pass


def main():
    path, port = sys.argv[1], int(sys.argv[2])
    server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    server.bind(("0.0.0.0", port))
    server.listen(1)
    print(f"relay listening port={port}", flush=True)
    while True:
        viewer, _ = server.accept()
        bridge = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        try:
            bridge.connect(path)
        except OSError as error:
            print(f"relay bridge unavailable: {error}", flush=True)
            viewer.close()
            bridge.close()
            continue
        print("relay viewer connected", flush=True)
        threading.Thread(target=watch_viewer, args=(viewer, bridge), daemon=True).start()
        try:
            while data := bridge.recv(65536):
                viewer.sendall(data)
        except OSError:
            pass
        for side in (viewer, bridge):
            try:
                side.close()
            except OSError:
                pass
        print("relay viewer disconnected", flush=True)


if __name__ == "__main__":
    main()
