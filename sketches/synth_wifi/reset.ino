// Reset (2026-11-25): Device > Reset, app Settings, commands "defaults" / "factoryreset" (app or USB only).
//   Reset settings: every parameter back to its default (as "defaults"); sounds, WiFi, paired phones stay.
//   Factory reset:  the whole NVS partition erased (settings, home WiFi, paired phones, profile/nickname, highscores,
//                   the Turemin WiFi password, preset guard) and a restart. At the start the presets' file system is
//                   formatted (presetStorageSetup: no "presets/init" = a new board) and the factory sounds come back:
//                   the Turemin is like new (tutorial, new WiFi password = join again with the new QR code).
#include <esp_partition.h>

void settingsReset() {
  markDirty();
  loadDefaults();
  boardDefaults();
  for (int i = 0; i < P_COUNT; i++) printParam(i);
  emit("P end");
}

void factoryReset() {
  emit("FACTORY reset: erasing everything, the Turemin restarts like new");
  menuToast("Factory reset ...");
  delay(400);  // the message and the toast get out
  ws.closeAll();
  const esp_partition_t *nvs = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, nullptr);
  if (nvs) esp_partition_erase_range(nvs, 0, nvs->size);
  delay(100);
  esp_restart();
}
