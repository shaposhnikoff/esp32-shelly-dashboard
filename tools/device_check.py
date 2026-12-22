"""Reset the USB-connected display and verify NTP and a real Shelly reading."""

import time
from pathlib import Path

import serial
import typer
from esptool.reset import HardReset

ROOT = Path(__file__).resolve().parents[1]


def main(port: str, timeout_seconds: float = 90.0) -> None:
    """Capture one physical boot and require NTP plus one valid meter reading."""
    log_path = ROOT / ".pio" / "verification" / "device-boot.log"
    log_path.parent.mkdir(parents=True, exist_ok=True)
    device = serial.Serial(baudrate=115200, timeout=0.5)
    device.port = port
    device.dtr = False
    device.rts = False
    with device, log_path.open("w", encoding="utf-8") as log:
        device.reset_input_buffer()
        HardReset(device, uses_usb=True)()
        deadline = time.monotonic() + timeout_seconds
        synchronized = False
        reading_received = False
        while time.monotonic() < deadline:
            line = device.readline().decode("utf-8", errors="replace").rstrip()
            if not line:
                continue
            log.write(line + "\n")
            log.flush()
            typer.echo(line)
            if any(marker in line for marker in ("abort()", "Guru Meditation", "assert failed")):
                typer.echo("DEVICE_CHECK_FAILED: firmware aborted during boot", err=True)
                raise typer.Exit(1)
            if "UTC synchronized" in line:
                synchronized = True
            if "Shelly connected" in line:
                reading_received = True
            if synchronized and reading_received:
                typer.echo("DEVICE_CHECK_PASSED: real boot synchronized UTC and read the Shelly")
                return
    typer.echo(
        "DEVICE_CHECK_FAILED: NTP and a Shelly reading not both observed within timeout", err=True
    )
    raise typer.Exit(1)


if __name__ == "__main__":
    typer.run(main)
