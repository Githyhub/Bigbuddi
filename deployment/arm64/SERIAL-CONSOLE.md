# Serial console: COM17 at 115200 baud

Expected serial settings:

- Port: `COM17`
- Speed: `115200`
- Data bits: `8`
- Parity: `none`
- Stop bits: `1`
- Flow control: `none`

Windows must list COM17 in Device Manager before it can be opened. If it is absent:

1. Power the ARM device and reconnect the USB serial adapter.
2. Confirm the adapter driver is installed.
3. Check **Device Manager → Ports (COM & LPT)** for the newly assigned COM number.
4. Close PuTTY, Arduino Serial Monitor, or any other program that may own the port.

Example PuTTY settings: connection type **Serial**, serial line **COM17**, speed **115200**, flow control **None**.

Once logged into the ARM64 target, useful checks are:

```bash
uname -m
cat /etc/os-release
ip -brief address
df -h
```

The first command must report `aarch64` or `arm64` for this SDK bundle.
