import { ESPLoader, Transport } from "esptool-js";
import { md5 } from "js-md5";

const FLASH_SIZE = "16MB";

export class WriteError extends Error {}

async function sha256(data) {
  const digest = await crypto.subtle.digest("SHA-256", data);
  return [...new Uint8Array(digest)].map((byte) => byte.toString(16).padStart(2, "0")).join("");
}

/** Downloads every image named in firmware.json and checks its hash. */
export async function downloadFirmware(manifest) {
  return Promise.all(
    manifest.parts.map(async (part) => {
      const response = await fetch(part.path, { cache: "no-cache" });
      if (!response.ok) throw new Error(`Не удалось загрузить ${part.path}: HTTP ${response.status}`);
      const data = new Uint8Array(await response.arrayBuffer());
      if ((await sha256(data)) !== part.sha256) {
        throw new Error(`Файл ${part.path} повреждён при загрузке. Обновите страницу`);
      }
      return { address: part.address, data };
    }),
  );
}

/** Writes the images to an ESP32-S3 and restarts it. */
export async function flash(port, images, { onStatus, onProgress, onLog }) {
  const transport = new Transport(port, false);
  const loader = new ESPLoader({
    transport,
    baudrate: 460800,
    romBaudrate: 115200,
    terminal: { clean() {}, write: onLog, writeLine: (line) => onLog(`${line}\n`) },
  });
  try {
    onStatus("Подключаюсь к плате");
    await loader.main();
    if (loader.chip.CHIP_NAME !== "ESP32-S3") {
      throw new Error(`Это ${loader.chip.CHIP_NAME}, а прошивка сделана для ESP32-S3`);
    }
    const size = await loader.detectFlashSize();
    if (size !== FLASH_SIZE) {
      throw new Error(`У платы ${size ?? "неизвестный размер"} флеш-памяти, а нужно ${FLASH_SIZE}`);
    }
    onStatus("Записываю прошивку");
    const total = images.reduce((sum, image) => sum + image.data.length, 0);
    try {
      await loader.writeFlash({
        fileArray: images,
        flashMode: "keep",
        flashFreq: "keep",
        flashSize: "keep",
        eraseAll: false,
        compress: true,
        calculateMD5Hash: (image) => md5(image),
        reportProgress(index, written, size) {
          const before = images.slice(0, index).reduce((sum, image) => sum + image.data.length, 0);
          onProgress((before + (written / size) * images[index].data.length) / total);
        },
      });
    } catch (error) {
      throw new WriteError("Запись прервалась. Проверьте кабель и прошейте ещё раз", { cause: error });
    }
    onStatus("Перезапускаю плату");
    await loader.after("hard_reset");
  } finally {
    // The port may already be gone when the board was unplugged.
    await transport.disconnect().catch(() => {});
  }
}
