# Developer Debug Server

Color Splash NX includes an optional network debug server for developers (off by default). When enabled, the Switch listens on TCP port **6543** on your local network with **no password** — leave it off for normal play.

## Enabling
1. Open the Settings Overlay (hold `Minus` for 0.5 s).
2. Go to **Dev** → enable **Show developer options** → enable **Debug server (network)**.
3. Restart the game. The session log prints the console's IP address and port.

## Client (`tools/switch/wwhd_debug.py`)
```bash
echo <console-ip> > build/switch_host.txt
python3 tools/switch/wwhd_debug.py info
python3 tools/switch/wwhd_debug.py log
python3 tools/switch/wwhd_debug.py shot out.png
python3 tools/switch/wwhd_debug.py lastlog session.log
python3 tools/switch/wwhd_debug.py press A
```
