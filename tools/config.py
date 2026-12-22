"""Parse deployment configuration and emit read-only C constants."""

import os
import re
import tempfile
import tomllib
from pathlib import Path
from typing import Annotated, Literal, Self

from pydantic import BaseModel, ConfigDict, Field, SecretStr, field_validator, model_validator
from pydantic_core import PydanticCustomError

from tools.timezone import timezone_posix

ClockTime = Annotated[str, Field(pattern=r"^([01][0-9]|2[0-3]):[0-5][0-9]$")]


def check_host(value: str, field: str) -> None:
    """Accept a DNS hostname or IPv4 literal without injection characters."""
    if len(value) > 253 or not re.fullmatch(r"[a-zA-Z0-9](?:[a-zA-Z0-9.-]*[a-zA-Z0-9])?", value):
        raise PydanticCustomError(field, "contains an invalid hostname")
    if any(
        not label or len(label) > 63 or label.startswith("-") or label.endswith("-")
        for label in value.split(".")
    ):
        raise PydanticCustomError(field, "contains an invalid DNS label")


def minutes(value: str) -> int:
    """Convert a validated HH:MM time to minutes after midnight."""
    hours, mins = value.split(":")
    return int(hours) * 60 + int(mins)


class ConfigModel(BaseModel):
    """Reject unknown fields and coercion at the deployment boundary."""

    model_config = ConfigDict(frozen=True, extra="forbid", strict=True)


class WifiConfig(ConfigModel):
    """Credentials embedded in flash, never printed."""

    ssid: str
    password: SecretStr

    @field_validator("ssid")
    @classmethod
    def valid_ssid(cls, value: str) -> str:
        """Enforce the ESP-IDF byte limit and forbid embedded NULs."""
        if not 1 <= len(value.encode("utf-8")) <= 32 or "\0" in value:
            raise PydanticCustomError("ssid", "must contain 1..32 UTF-8 bytes without NUL")
        return value

    @field_validator("password")
    @classmethod
    def valid_password(cls, value: SecretStr) -> SecretStr:
        """Allow open, WPA passphrase, or WPA hexadecimal PSK."""
        text = value.get_secret_value()
        if text == "" or re.fullmatch(r"[\x20-\x7e]{8,63}|[0-9a-fA-F]{64}", text):
            return value
        raise PydanticCustomError("password", "must be empty, 8..63 ASCII, or 64 hex digits")


class TimeConfig(ConfigModel):
    """Time policy with an explicitly supported timezone mapping."""

    ntp_servers: Annotated[list[str], Field(min_length=1, max_length=3)]
    sync_interval_seconds: Annotated[int, Field(ge=60, le=86400)]
    timezone: Literal["Europe/Kyiv", "Etc/UTC", "UTC"]

    @field_validator("ntp_servers")
    @classmethod
    def valid_servers(cls, servers: list[str]) -> list[str]:
        """Accept DNS hostnames or IPv4 literals without injection characters."""
        for server in servers:
            check_host(server, "ntp_servers")
        if len(set(servers)) != len(servers):
            raise PydanticCustomError("ntp_servers", "must not contain duplicate servers")
        return servers


class ShellyConfig(ConfigModel):
    """Energy meter address, API generation and polling policy."""

    host: str
    model: Literal["pro3em", "3em"]
    poll_seconds: Annotated[int, Field(ge=1, le=60)]
    stale_after_seconds: Annotated[int, Field(ge=3, le=600)]

    @field_validator("host")
    @classmethod
    def valid_host(cls, value: str) -> str:
        """Accept an address the firmware can resolve: no scheme, port or mDNS name."""
        check_host(value, "host")
        if value.lower().endswith(".local"):
            raise PydanticCustomError("host", "must not be a .local name")
        return value

    @model_validator(mode="after")
    def stale_exceeds_poll(self) -> Self:
        """Prevent a healthy meter from looking disconnected between polls."""
        if self.stale_after_seconds <= self.poll_seconds:
            raise PydanticCustomError("stale", "stale_after_seconds must exceed poll_seconds")
        return self


class MainsConfig(ConfigModel):
    """Scale end and voltage limits."""

    breaker_amps: Annotated[int, Field(ge=6, le=125)]
    voltage_min: Annotated[int, Field(ge=100, le=300)]
    voltage_max: Annotated[int, Field(ge=100, le=300)]

    @model_validator(mode="after")
    def limits_ordered(self) -> Self:
        """Reject limits that would flag every voltage."""
        if self.voltage_min >= self.voltage_max:
            raise PydanticCustomError("limits", "voltage_min must be below voltage_max")
        return self


class DisplayConfig(ConfigModel):
    """Brightness of both themes and the night period in local time."""

    brightness_day: Annotated[int, Field(ge=0, le=100)]
    brightness_night: Annotated[int, Field(ge=0, le=100)]
    night_start: ClockTime
    night_end: ClockTime


class DashboardConfig(ConfigModel):
    """All supported deployment parameters."""

    board: Literal["waveshare-esp32-s3-touch-lcd-5b"]
    wifi: WifiConfig
    shelly: ShellyConfig
    mains: MainsConfig
    display: DisplayConfig
    time: TimeConfig


def load_config(path: Path) -> DashboardConfig:
    """Load TOML into the validated configuration contract."""
    with path.open("rb") as source:
        return DashboardConfig.model_validate(tomllib.load(source))


def c_string(value: str) -> str:
    """Use fixed-width octal escapes to preserve arbitrary UTF-8 bytes safely."""
    return '"' + "".join(f"\\{byte:03o}" for byte in value.encode("utf-8")) + '"'


def render_header(config: DashboardConfig, web: bool = False) -> str:
    """Render compile-time constants without mutable configuration storage."""
    servers = ", ".join(c_string(server) for server in config.time.ntp_servers)
    return "\n".join(
        [
            "/* Generated from deployment TOML. Contains credentials. Do not commit. */",
            "#pragma once",
            "#define DASH_BOARD_5B 1",
            f"#define DASH_WEB_BUILD {int(web)}",
            f"#define DASH_WIFI_SSID {c_string(config.wifi.ssid)}",
            f"#define DASH_WIFI_PASSWORD {c_string(config.wifi.password.get_secret_value())}",
            f"#define DASH_NTP_SERVERS {{{servers}}}",
            f"#define DASH_NTP_SERVER_COUNT {len(config.time.ntp_servers)}",
            f"#define DASH_SYNC_INTERVAL_SECONDS {config.time.sync_interval_seconds}",
            f"#define DASH_TIMEZONE_POSIX {c_string(timezone_posix(config.time.timezone))}",
            f"#define DASH_SHELLY_HOST {c_string(config.shelly.host)}",
            f"#define DASH_SHELLY_GEN1 {int(config.shelly.model == '3em')}",
            f"#define DASH_POLL_SECONDS {config.shelly.poll_seconds}",
            f"#define DASH_STALE_SECONDS {config.shelly.stale_after_seconds}",
            f"#define DASH_BREAKER_AMPS {config.mains.breaker_amps}",
            f"#define DASH_VOLTAGE_MIN {config.mains.voltage_min}",
            f"#define DASH_VOLTAGE_MAX {config.mains.voltage_max}",
            f"#define DASH_BRIGHTNESS_DAY {config.display.brightness_day}",
            f"#define DASH_BRIGHTNESS_NIGHT {config.display.brightness_night}",
            f"#define DASH_NIGHT_START {minutes(config.display.night_start)}",
            f"#define DASH_NIGHT_END {minutes(config.display.night_end)}",
            "",
        ]
    )


def write_header(config: DashboardConfig, destination: Path, web: bool = False) -> bool:
    """Atomically replace changed headers, retaining timestamps for unchanged input."""
    content = render_header(config, web)
    if destination.exists() and destination.read_text() == content:
        return False
    destination.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(
        mode="w", encoding="utf-8", dir=destination.parent, delete=False
    ) as target:
        target.write(content)
        temporary = Path(target.name)
    os.replace(temporary, destination)
    return True
