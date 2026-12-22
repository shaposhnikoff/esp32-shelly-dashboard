import assert from "node:assert/strict";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import test from "node:test";
import { CONFIG_ADDRESS, CONFIG_SIZE, encodeSettings, parseSettings, SettingsError } from "../settings.js";

const form = {
  ssid: "Дача 2", password: "correct horse", host: " 192.168.10.69 ", model: "pro3em",
  breaker_amps: "25", voltage_min: "207", voltage_max: "253",
  brightness_day: "80", brightness_night: "20", night_start: "22:00", night_end: "07:00",
};

test("valid form values become the settings block", () => {
  const settings = parseSettings(form);
  assert.equal(settings.host, "192.168.10.69");
  assert.equal(settings.night_start, 1320);
  const block = encodeSettings(settings);
  assert.equal(block.length, CONFIG_SIZE);
  // The native C test reads this file, so both sides agree on the format.
  mkdirSync(new URL("../../.pio/native/", import.meta.url), { recursive: true });
  writeFileSync(new URL("../../.pio/native/settings.bin", import.meta.url), block);
});

test("address and size match partitions.csv", () => {
  const table = readFileSync(new URL("../../partitions.csv", import.meta.url), "utf8");
  const row = table.split("\n").find((line) => line.startsWith("config,")).split(",");
  assert.equal(Number(row[3]), CONFIG_ADDRESS);
  assert.equal(Number(row[4]), CONFIG_SIZE);
});

test("invalid values name their field", () => {
  const cases = [
    ["ssid", ""], ["ssid", "я".repeat(17)], ["password", "short"], ["password", "пароль-пароль"],
    ["host", ""], ["host", "http://192.168.10.69"], ["host", "shelly.local"], ["host", "a b"],
    ["model", "em"], ["breaker_amps", "5"], ["breaker_amps", "25.5"], ["breaker_amps", ""],
    ["voltage_max", "200"], ["brightness_day", "101"], ["night_start", "24:00"], ["night_end", ""],
  ];
  for (const [field, value] of cases) {
    assert.throws(
      () => parseSettings({ ...form, [field]: value }),
      (error) => error instanceof SettingsError && error.field === field,
      `${field}=${value}`,
    );
  }
  assert.equal(parseSettings({ ...form, password: "" }).password, "");
});
