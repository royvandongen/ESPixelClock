// Safety nets for updating a clock that has no easy serial access.
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <esp_flash.h>

// Crash-loop guard: after repeated crashes shortly after boot, boot the other app slot
// (the previous firmware). The old bootloader on this board has no rollback of its own.
#define BOOTGUARD_MAGIC 0x45504347UL
#define BOOTGUARD_MAX_CRASHES 3
RTC_NOINIT_ATTR uint32_t bootGuardMagic;
RTC_NOINIT_ATTR uint32_t bootGuardCrashes;

void bootGuardCheck() {
  esp_reset_reason_t r = esp_reset_reason();
  bool crashed = (r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT || r == ESP_RST_WDT);
  if (bootGuardMagic != BOOTGUARD_MAGIC || !crashed) {
    bootGuardMagic = BOOTGUARD_MAGIC;
    bootGuardCrashes = 0;
    return;
  }
  if (++bootGuardCrashes < BOOTGUARD_MAX_CRASHES) return;
  bootGuardCrashes = 0;
  const esp_partition_t *other = esp_ota_get_next_update_partition(NULL);
  if (other && esp_ota_set_boot_partition(other) == ESP_OK) { // verifies the image first
    ets_printf("bootguard: reverting to the previous firmware\n");
    esp_restart();
  }
}

void bootGuardHealthy() { // call from loop()
  if (millis() > 60000UL) bootGuardCrashes = 0;
}

// One-time full flash download over HTTP. Only built when BACKUP_TOKEN is defined.
// The image contains the Wi-Fi password. GET /backup/done turns it off for good.
void setupBackup(AsyncWebServer &srv) {
#ifdef BACKUP_TOKEN
  Preferences p;
  p.begin("ESPixelClock", true);
  bool done = p.getString("bkdone", "") == BACKUP_TOKEN;
  p.end();
  if (done) return;
  srv.on("/backup/" BACKUP_TOKEN "/done", HTTP_GET, [](AsyncWebServerRequest *request) {
    Preferences q;
    q.begin("ESPixelClock", false);
    q.putString("bkdone", BACKUP_TOKEN);
    q.end();
    request->send(200, "text/plain", "backup disabled after next restart");
  });
  srv.on("/backup/" BACKUP_TOKEN "/flash.bin", HTTP_GET, [](AsyncWebServerRequest *request) {
    const size_t total = 0x400000;
    request->send(request->beginResponse("application/octet-stream", total,
      [](uint8_t *buf, size_t maxLen, size_t index) -> size_t {
        size_t n = min(maxLen, (size_t)(0x400000 - index));
        if (n > 1024) n = 1024;
        if (esp_flash_read(NULL, buf, index, n) != ESP_OK) return 0;
        return n;
      }));
  });
#endif
}
