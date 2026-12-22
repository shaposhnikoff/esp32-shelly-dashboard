import "@fontsource/roboto-condensed/cyrillic-400.css";
import "@fontsource/roboto-condensed/latin-400.css";
import "@fontsource/roboto-condensed/cyrillic-700.css";
import "@fontsource/roboto-condensed/latin-700.css";
import "./style.css";

import { downloadFirmware, flash, WriteError } from "./flash.js";
import { CONFIG_ADDRESS, encodeSettings, parseSettings, SettingsError } from "./settings.js";

const $ = (id) => document.getElementById(id);
const form = $("form");
const button = $("start");
const status = $("status");
const progress = $("progress");
const log = $("log");
let running = false;

function show(text, kind = "") {
  status.textContent = text;
  status.dataset.kind = kind;
}

function clearErrors() {
  for (const field of form.querySelectorAll("[aria-invalid]")) field.removeAttribute("aria-invalid");
  for (const message of form.querySelectorAll(".error")) message.textContent = "";
}

function showFieldError(error) {
  const field = form.elements[error.field];
  field.setAttribute("aria-invalid", "true");
  $(`${error.field}-error`).textContent = error.message;
  field.closest("details")?.setAttribute("open", "");
  field.focus();
}

function explain(error) {
  if (error instanceof WriteError) return error.message;
  if (error.name === "NotFoundError") return "Порт не выбран. Нажмите кнопку ещё раз и выберите плату";
  if (error.name === "NetworkError" || /open serial port|already open/i.test(error.message)) {
    return "Порт занят. Закройте монитор порта или другую программу и попробуйте ещё раз";
  }
  if (/connect|sync|timeout/i.test(error.message)) {
    return "Плата не отвечает. Зажмите BOOT, нажмите и отпустите RESET, отпустите BOOT и попробуйте ещё раз";
  }
  return `Не получилось: ${error.message}`;
}

function setRunning(value) {
  running = value;
  button.disabled = value;
  $("settings").disabled = value || $("keep").checked;
  $("keep").disabled = value;
}

async function start(event) {
  event.preventDefault();
  clearErrors();
  let settings = null;
  if (!$("keep").checked) {
    try {
      settings = encodeSettings(parseSettings(Object.fromEntries(new FormData(form))));
    } catch (error) {
      if (!(error instanceof SettingsError)) throw error;
      showFieldError(error);
      return;
    }
  }
  log.textContent = "";
  progress.hidden = true;
  setRunning(true);
  try {
    show("Выберите порт платы в окне браузера");
    const port = await navigator.serial.requestPort();
    show("Загружаю прошивку");
    const images = await downloadFirmware(manifest);
    if (settings) images.push({ address: CONFIG_ADDRESS, data: settings });
    progress.value = 0;
    progress.hidden = false;
    await flash(port, images, {
      onStatus: (text) => show(text),
      onProgress: (value) => (progress.value = value),
      onLog: (text) => log.append(text),
    });
    progress.value = 1;
    show("Готово. Если экран не включился, нажмите RESET на плате", "ok");
  } catch (error) {
    console.error(error);
    log.append(`${error.cause?.message ?? error.message}\n`);
    show(explain(error), "bad");
  } finally {
    setRunning(false);
  }
}

$("keep").addEventListener("change", () => {
  clearErrors();
  $("settings").disabled = $("keep").checked;
});
$("reveal").addEventListener("change", () => {
  form.elements.password.type = $("reveal").checked ? "text" : "password";
});
window.addEventListener("beforeunload", (event) => {
  if (running) event.preventDefault();
});
form.addEventListener("submit", start);

let manifest;
try {
  const response = await fetch("firmware.json", { cache: "no-cache" });
  if (!response.ok) throw new Error(`HTTP ${response.status}`);
  manifest = await response.json();
  $("version").textContent = `Сборка ${manifest.version} от ${manifest.date}`;
  if ("serial" in navigator) {
    button.disabled = false;
  } else {
    show("Этот браузер не умеет работать с USB. Откройте страницу в Chrome или Edge на компьютере", "bad");
  }
} catch (error) {
  show(`Не удалось загрузить описание прошивки: ${error.message}`, "bad");
}
