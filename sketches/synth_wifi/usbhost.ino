// USB host mode (#71): a USB-MIDI keyboard (e.g. Arturia MiniLab 3) plays the Turemin without a computer.
// "usbhost" 1 (Output > MIDI > USB port: keyboard, after a restart): the USB-C port is a host instead of the USB-MIDI
// device. The board cannot power the keyboard (USB-C is only a sink on V2.5), so a hub with its own power supply sits
// between: power -> hub PD input, Turemin -> the hub's cable, keyboard -> a hub port. Hubs work (CONFIG_USB_HOST_HUBS_SUPPORTED).
// The keyboard's messages go to midiInMessage() (midi.ino), the same as from a computer.

static usb_host_client_handle_t uhClient = nullptr;
static usb_device_handle_t uhDev = nullptr;      // the open MIDI keyboard (one at a time)
static usb_transfer_t *uhIn = nullptr;
static uint8_t uhIface = 0;
static volatile uint8_t uhNewAddr = 0;           // a device was enumerated (client callback -> client task)
static volatile bool uhGone = false;             // our keyboard was unplugged
static char uhName[32] = "";

static void uhEvent(const usb_host_client_event_msg_t *msg, void *) {
  if (msg->event == USB_HOST_CLIENT_EVENT_NEW_DEV) uhNewAddr = msg->new_dev.address;
  else if (msg->event == USB_HOST_CLIENT_EVENT_DEV_GONE && msg->dev_gone.dev_hdl == uhDev) uhGone = true;
}

// 4-byte USB-MIDI event packets, like from the computer
static void uhInDone(usb_transfer_t *t) {
  if (t->status == USB_TRANSFER_STATUS_COMPLETED) {
    for (int i = 0; i + 3 < t->actual_num_bytes; i += 4) {
      const uint8_t *p = t->data_buffer + i;
      uint8_t cin = p[0] & 0x0F;
      if (cin == 0x0F && p[1] >= 0xF8) midiClockIn(p[1]);
      else if (cin >= 0x08 && cin <= 0x0E) midiInMessage(p[1], p[2], p[3]);
    }
  }
  if (uhDev && !uhGone && t->status != USB_TRANSFER_STATUS_NO_DEVICE && t->status != USB_TRANSFER_STATUS_CANCELED)
    usb_host_transfer_submit(t);
}

static void uhOpen(uint8_t addr) {
  usb_device_handle_t dev;
  if (usb_host_device_open(uhClient, addr, &dev) != ESP_OK) return;
  const usb_config_desc_t *cfg;
  if (usb_host_get_active_config_descriptor(dev, &cfg) != ESP_OK) {
    usb_host_device_close(uhClient, dev);
    return;
  }
  // Walk the descriptors: an audio-class MIDI-streaming interface (class 1, subclass 3) with a bulk IN endpoint
  const uint8_t *d = (const uint8_t *)cfg;
  int total = cfg->wTotalLength, iface = -1, ep = 0, mps = 0;
  bool midiIf = false;
  for (int i = 0; i + 1 < total && d[i] >= 2; i += d[i]) {
    if (d[i + 1] == 4) {  // interface
      midiIf = d[i + 5] == 1 && d[i + 6] == 3;
      if (midiIf) iface = d[i + 2];
    } else if (d[i + 1] == 5 && midiIf && (d[i + 2] & 0x80) && (d[i + 3] & 3) == 2) {  // bulk IN endpoint
      ep = d[i + 2];
      mps = d[i + 4] | d[i + 5] << 8;
      break;
    }
  }
  usb_device_info_t info;
  char name[32] = "USB device";
  if (usb_host_device_info(dev, &info) == ESP_OK && info.str_desc_product) {  // UTF-16 -> ASCII
    int n = (info.str_desc_product->bLength - 2) / 2, k = 0;
    for (int j = 0; j < n && k < (int)sizeof(name) - 1; j++) {
      uint16_t c = info.str_desc_product->wData[j];
      name[k++] = c >= 32 && c < 127 ? (char)c : '?';
    }
    name[k] = 0;
  }
  if (!ep || uhDev) {  // not a MIDI device (or we already have one)
    emitf("USBHOST %s: %s", name, ep ? "a second MIDI device, ignored" : "not a MIDI device");
    usb_host_device_close(uhClient, dev);
    return;
  }
  if (usb_host_interface_claim(uhClient, dev, iface, 0) != ESP_OK ||
      usb_host_transfer_alloc(mps, 0, &uhIn) != ESP_OK) {
    emitf("ERR USBHOST %s: could not open its MIDI port", name);
    usb_host_device_close(uhClient, dev);
    return;
  }
  uhDev = dev;
  uhIface = iface;
  uhGone = false;
  strlcpy(uhName, name, sizeof(uhName));
  uhIn->device_handle = dev;
  uhIn->bEndpointAddress = ep;
  uhIn->callback = uhInDone;
  uhIn->num_bytes = mps;
  usb_host_transfer_submit(uhIn);
  const usb_device_desc_t *dd;
  int vid = 0, pid = 0;
  if (usb_host_get_device_descriptor(dev, &dd) == ESP_OK) {
    vid = dd->idVendor;
    pid = dd->idProduct;
  }
  emitf("USBHOST keyboard connected: %s (VID %04X PID %04X)", name, vid, pid);
  char t[48];
  snprintf(t, sizeof(t), "%s connected", name);
  menuToast(t);
}

static void uhClose() {
  if (!uhDev) return;
  midiInMessage(0xB0, 123, 0);  // all notes off (also the sustain)
  midiWheel = 0;
  usb_host_interface_release(uhClient, uhDev, uhIface);
  if (uhIn) {
    usb_host_transfer_free(uhIn);
    uhIn = nullptr;
  }
  usb_host_device_close(uhClient, uhDev);
  uhDev = nullptr;
  uhGone = false;
  emitf("USBHOST keyboard unplugged: %s", uhName);
  char t[48];
  snprintf(t, sizeof(t), "%s unplugged", uhName);
  menuToast(t);
}

static void uhLibTask(void *) {
  while (true) {
    uint32_t flags;
    usb_host_lib_handle_events(portMAX_DELAY, &flags);
    if (flags & USB_HOST_LIB_EVENT_FLAGS_NO_CLIENTS) usb_host_device_free_all();
  }
}

static void uhClientTask(void *) {
  usb_host_client_config_t cc = {};
  cc.is_synchronous = false;
  cc.max_num_event_msg = 5;
  cc.async.client_event_callback = uhEvent;
  cc.async.callback_arg = nullptr;
  if (usb_host_client_register(&cc, &uhClient) != ESP_OK) {
    emit("ERR USBHOST client");
    vTaskDelete(nullptr);
  }
  while (true) {
    usb_host_client_handle_events(uhClient, pdMS_TO_TICKS(20));
    if (uhNewAddr) {
      uint8_t a = uhNewAddr;
      uhNewAddr = 0;
      uhOpen(a);
    }
    if (uhGone) uhClose();
  }
}

// 2026-11-24: a crash dump (interrupt watchdog) showed the task "usbhost" in the middle of a preset file write: 28 presets
// lost their directory entries. The host tasks pause while presets are written (presets.ino); a pressed key waits that long.
static TaskHandle_t uhLibHandle = nullptr, uhCliHandle = nullptr;
void usbHostPause(bool pause) {
  if (!usbHostMode || !uhLibHandle || !uhCliHandle) return;
  if (pause) {
    vTaskSuspend(uhCliHandle);
    vTaskSuspend(uhLibHandle);
  } else {
    vTaskResume(uhLibHandle);
    vTaskResume(uhCliHandle);
  }
}

void usbHostStart() {
  usb_host_config_t hc = {};
  hc.skip_phy_setup = false;
  hc.intr_flags = ESP_INTR_FLAG_LEVEL1;
  esp_err_t e = usb_host_install(&hc);
  if (e != ESP_OK) {
    emitf("ERR USBHOST install %d", (int)e);
    return;
  }
  xTaskCreatePinnedToCore(uhLibTask, "usbhost", 2048, nullptr, 4, &uhLibHandle, 0);
  xTaskCreatePinnedToCore(uhClientTask, "usbmidi", 2560, nullptr, 4, &uhCliHandle, 0);
  emit("USBHOST on: plug a USB-MIDI keyboard into a powered hub on the USB-C port");
}

// "usbhost": status
void usbHostStatus() {
  if (!usbHostMode) emit("USBHOST off (USB port: computer)");
  else emitf("USBHOST on, keyboard: %s", uhDev ? uhName : "none");
}
