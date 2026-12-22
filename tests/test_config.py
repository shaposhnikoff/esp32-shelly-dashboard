"""Deployment boundary tests: invalid input cannot reach a flash command."""

import os
import subprocess
from pathlib import Path

import pytest
from pydantic import ValidationError
from typer.testing import CliRunner

from tools.config import load_config, render_header, write_header
from tools.dashctl import app

ROOT = Path(__file__).resolve().parents[1]
EXAMPLE = (ROOT / "dashboard.config.example.toml").read_text()


@pytest.mark.parametrize(
    ("before", "after", "field"),
    [
        ("brightness_day = 80", "brightness_day = 101", "display.brightness_day"),
        ("brightness_night = 20", "brightness_night = true", "display.brightness_night"),
        ('night_start = "22:00"', 'night_start = "24:00"', "display.night_start"),
        ('night_end = "07:00"', 'night_end = "7:00"', "display.night_end"),
        ('password = "CHANGE_ME_123"', 'password = "secret"', "wifi.password"),
        ('ssid = "YOUR_WIFI_SSID"', 'ssid = ""', "wifi.ssid"),
        ('host = "192.168.10.69"', 'host = "http://192.168.10.69"', "shelly.host"),
        ('host = "192.168.10.69"', 'host = "shelly.local"', "shelly.host"),
        ('model = "pro3em"', 'model = "em"', "shelly.model"),
        ("poll_seconds = 2", "poll_seconds = 0", "shelly.poll_seconds"),
        ("poll_seconds = 2", "poll_seconds = 10", "shelly"),
        ("breaker_amps = 25", "breaker_amps = 0", "mains.breaker_amps"),
        ("voltage_min = 207", "voltage_min = 260", "mains"),
        ('timezone = "Europe/Kyiv"', 'timezone = "Europe/Unknown"', "time.timezone"),
        ('"pool.ntp.org"', '"bad/server"', "time.ntp_servers"),
        ('"pool.ntp.org"', '"time.google.com"', "time.ntp_servers"),
        ("breaker_amps = 25", "breaker_amp = 25", "mains.breaker_amp"),
        ('board = "waveshare-esp32-s3-touch-lcd-5b"', 'board = "5B"', "board"),
    ],
)
def test_invalid_field_is_rejected_without_disclosing_values(
    tmp_path: Path, before: str, after: str, field: str
) -> None:
    assert before in EXAMPLE
    config = tmp_path / "invalid.toml"
    config.write_text(EXAMPLE.replace(before, after))

    result = CliRunner().invoke(app, ["validate", str(config)])

    assert result.exit_code == 2
    assert field in result.output
    assert "CHANGE_ME_123" not in result.output
    assert "secret" not in result.output


def test_invalid_deploy_stops_before_platformio(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    config = tmp_path / "invalid.toml"
    config.write_text(EXAMPLE.replace("brightness_day = 80", "brightness_day = -1"))
    marker = tmp_path / "pio-was-called"
    pio = tmp_path / "pio"
    pio.write_text(f'#!/bin/sh\ntouch "{marker}"\nexit 42\n')
    pio.chmod(0o700)
    monkeypatch.setenv("PATH", f"{tmp_path}{os.pathsep}{os.environ['PATH']}")

    result = CliRunner().invoke(app, ["deploy", str(config), "--port", "test-port"])

    assert result.exit_code == 2
    assert not marker.exists()


def test_malformed_toml_error_does_not_echo_password(tmp_path: Path) -> None:
    config = tmp_path / "broken.toml"
    config.write_text('password = "VERY_PRIVATE" invalid\n')

    result = CliRunner().invoke(app, ["validate", str(config)])

    assert result.exit_code == 2
    assert "TOML" in result.output
    assert "VERY_PRIVATE" not in result.output


def test_header_values_and_permissions(tmp_path: Path) -> None:
    config_path = tmp_path / "dashboard.toml"
    config_path.write_text(EXAMPLE.replace('model = "pro3em"', 'model = "3em"'))
    header = tmp_path / "generated" / "dash_config.h"
    config = load_config(config_path)
    assert write_header(config, header)
    text = header.read_text()

    assert "#define DASH_SHELLY_GEN1 1\n" in text
    assert "#define DASH_NIGHT_START 1320\n" in text
    assert "#define DASH_NIGHT_END 420\n" in text
    assert "#define DASH_BREAKER_AMPS 25\n" in text
    assert header.stat().st_mode & 0o777 == 0o600
    assert not write_header(config, header)
    assert "#define DASH_SHELLY_GEN1 0\n" in render_header(
        load_config(ROOT / "dashboard.config.example.toml")
    )


def test_generated_strings_survive_the_c_compiler(tmp_path: Path) -> None:
    config = tmp_path / "dashboard.toml"
    config.write_text(EXAMPLE.replace('ssid = "YOUR_WIFI_SSID"', """ssid = 'Київ"\\123'"""))
    write_header(load_config(config), tmp_path / "dash_config.h")
    (tmp_path / "consumer.c").write_text(
        '#include <stdio.h>\n#include "dash_config.h"\n'
        'int main(void) {fputs(DASH_WIFI_SSID "|" DASH_SHELLY_HOST "/x", stdout); return 0;}\n'
    )
    subprocess.run(["/usr/bin/cc", "consumer.c", "-o", "consumer"], cwd=tmp_path, check=True)

    result = subprocess.run(["./consumer"], cwd=tmp_path, check=True, capture_output=True)

    assert result.stdout == 'Київ"\\123|192.168.10.69/x'.encode()


def test_web_build_reads_settings_from_flash(tmp_path: Path) -> None:
    header = tmp_path / "dash_config.h"
    arguments = ["generate", str(ROOT / "dashboard.config.example.toml"), str(header)]

    assert CliRunner().invoke(app, arguments).exit_code == 0
    assert "#define DASH_WEB_BUILD 0\n" in header.read_text()
    assert CliRunner().invoke(app, arguments, env={"DASH_WEB": "1"}).exit_code == 0
    assert "#define DASH_WEB_BUILD 1\n" in header.read_text()


def test_configuration_is_immutable() -> None:
    config = load_config(ROOT / "dashboard.config.example.toml")

    with pytest.raises(ValidationError, match="frozen"):
        config.display.brightness_day = 20
