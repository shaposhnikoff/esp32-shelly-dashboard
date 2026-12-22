// The settings block that the firmware reads from the "config" partition.
// Limits match tools/config.py and src/settings_parse.c.

export const CONFIG_ADDRESS = 0x710000;
export const CONFIG_SIZE = 4096;

export class SettingsError extends Error {
  constructor(field, message) {
    super(message);
    this.field = field;
  }
}

const bytes = (text) => new TextEncoder().encode(text);

function crc32(data) {
  let crc = 0xffffffff;
  for (const byte of data) {
    crc ^= byte;
    for (let bit = 0; bit < 8; bit++) crc = (crc >>> 1) ^ (crc & 1 ? 0xedb88320 : 0);
  }
  return ~crc >>> 0;
}

function integer(values, field, minimum, maximum) {
  const text = String(values[field]).trim();
  const value = Number(text);
  if (!/^\d+$/.test(text) || value < minimum || value > maximum) {
    throw new SettingsError(field, `Введите целое число от ${minimum} до ${maximum}`);
  }
  return value;
}

function minutes(values, field) {
  const match = /^([01]\d|2[0-3]):([0-5]\d)$/.exec(values[field]);
  if (!match) throw new SettingsError(field, "Введите время в виде 22:00");
  return Number(match[1]) * 60 + Number(match[2]);
}

function host(value) {
  const text = value.trim();
  if (/^[a-z]+:\/\//i.test(text) || text.includes("/")) {
    throw new SettingsError("host", "Введите только адрес, без http:// и пути");
  }
  const labels = text.split(".");
  const valid =
    text.length <= 253 && labels.every((label) => /^[a-z0-9]([a-z0-9-]{0,61}[a-z0-9])?$/i.test(label));
  if (!valid) throw new SettingsError("host", "Введите IP-адрес, например 192.168.10.69");
  if (/\.local$/i.test(text)) {
    throw new SettingsError("host", "Адреса .local не поддерживаются, введите IP-адрес");
  }
  return text;
}

/** Validates the form values and returns the object stored on the board. */
export function parseSettings(values) {
  const ssidLength = bytes(values.ssid).length;
  if (ssidLength < 1 || ssidLength > 32 || values.ssid.includes("\0")) {
    throw new SettingsError("ssid", "Введите имя сети, не длиннее 32 байт (16 русских букв)");
  }
  if (!/^([\x20-\x7e]{8,63}|[0-9a-f]{64})?$/i.test(values.password)) {
    throw new SettingsError(
      "password",
      "От 8 до 63 латинских символов. Для открытой сети оставьте поле пустым",
    );
  }
  if (!["pro3em", "3em"].includes(values.model)) {
    throw new SettingsError("model", "Выберите модель счётчика");
  }
  const settings = {
    ssid: values.ssid,
    password: values.password,
    host: host(values.host),
    model: values.model,
    poll_seconds: 2,
    stale_after_seconds: 10,
    breaker_amps: integer(values, "breaker_amps", 6, 125),
    voltage_min: integer(values, "voltage_min", 100, 300),
    voltage_max: integer(values, "voltage_max", 100, 300),
    brightness_day: integer(values, "brightness_day", 0, 100),
    brightness_night: integer(values, "brightness_night", 0, 100),
    night_start: minutes(values, "night_start"),
    night_end: minutes(values, "night_end"),
  };
  if (settings.voltage_min >= settings.voltage_max) {
    throw new SettingsError("voltage_max", "Верхний порог должен быть больше нижнего");
  }
  return settings;
}

/** Encodes "DASHCFG1", length, CRC-32 and JSON, padded to one flash sector. */
export function encodeSettings(settings) {
  const json = bytes(JSON.stringify(settings));
  const block = new Uint8Array(CONFIG_SIZE).fill(0xff);
  if (json.length > CONFIG_SIZE - 16) throw new Error("Settings do not fit");
  const view = new DataView(block.buffer);
  block.set(bytes("DASHCFG1"));
  view.setUint32(8, json.length, true);
  view.setUint32(12, crc32(json), true);
  block.set(json, 16);
  return block;
}
