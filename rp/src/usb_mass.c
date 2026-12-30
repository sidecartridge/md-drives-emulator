/**
 * File: usb_mass.c
 * Author: Diego Parrilla Santamaría
 * Date: June 2024
 * Copyright: 2024 - GOODDATA LABS SL
 * Description: USB Mass storage device for the SD card
 */

#include "include/usb_mass.h"

#include "hw_config.h"

static DWORD sz_drv;
static DWORD sz_sect = 0;
static BYTE msc_sector_buf[FF_MAX_SS];

static bool ejected = false;
static bool mounted = false;

// SCSI SYNCHRONIZE CACHE (10); TinyUSB has no name for it.
#define USB_MASS_SCSI_SYNCHRONIZE_CACHE 0x35

// One chunk buffer lets the SD card work while USB moves the previous or next
// chunk: usb_mass_poll() runs from the main loop while the USB interrupt
// streams packets. Reads fill it ahead with the next sequential chunk; writes
// park a chunk in it and return at once, so the card write overlaps the
// reception of the next one. Only one use at a time: a write discards any
// read-ahead, and every callback finishes a parked write first so the host
// always reads back what it wrote.
typedef enum {
  CHUNK_EMPTY,
  CHUNK_READ_AHEAD,
  CHUNK_WRITE_PENDING,
} chunk_state_t;

static uint8_t chunk_buf[CFG_TUD_MSC_EP_BUFSIZE] __attribute__((aligned(4)));
static chunk_state_t chunk_state = CHUNK_EMPTY;
static uint32_t chunk_lba;
static uint32_t chunk_sectors;
static bool read_ahead_wanted = false;
static uint32_t read_ahead_lba;
// A parked write that failed was already acknowledged to the host, so the
// failure can only be reported later. From then on every write and cache sync
// fails until USB starts again, with the next cable, so the host cannot carry
// on as if the data had been stored.
static bool write_failed = false;
// The card driver may still have the last write open, and since when
#define USB_MASS_WRITE_IDLE_US 200000
static bool write_open = false;
static uint32_t write_open_at;
static uint32_t write_next;  // the sector after it
// The computer has written to the card since the app last mounted it
static bool host_wrote = false;

static void usb_mass_activity_begin(void) {
#ifdef BLINK_H
  blink_trafficDip();
#endif
}

// The LED comes back on from blink_poll() once the traffic stops, instead of
// being switched on and off around every transfer.
static void usb_mass_activity_end(void) {}

static bool usb_mass_range_valid(uint32_t lba, uint32_t offset,
                                 uint32_t bufsize) {
  if (sz_sect == 0) return false;

  uint64_t start_lba = (uint64_t)lba + (offset / sz_sect);
  uint64_t sectors_touched =
      ((uint64_t)(offset % sz_sect) + bufsize + sz_sect - 1) / sz_sect;

  return sectors_touched == 0 || (start_lba + sectors_touched) <= sz_drv;
}

// Whole sectors of a chunk that fits the chunk buffer.
static bool usb_mass_chunk_aligned(uint32_t offset, uint32_t bufsize) {
  return (offset % sz_sect) == 0 && (bufsize % sz_sect) == 0 &&
         bufsize <= sizeof(chunk_buf);
}

// Sector by sector: a read of several sectors ends with the card's stop
// command (CMD12), and a card can stay busy for good after one.
static DRESULT usb_mass_read(uint8_t *buf, uint32_t lba, uint32_t sectors) {
  DRESULT res = RES_OK;
  for (uint32_t i = 0; i < sectors && res == RES_OK; i++) {
    res = disk_read(0, buf + i * sz_sect, lba + i, 1);
  }
  return res;
}

// End the write that the card driver keeps open for a next chunk. Until then
// the card refuses other commands, such as the one that asks its size. Some
// cards tell only now, and only once, that they could not store the data.
// disk_ioctl(CTRL_SYNC) hides that answer: ask the card driver itself.
static void usb_mass_end_write(void) {
  write_open = false;
  sd_card_t *card = sd_get_by_num(0);
  if (card->sync(card) != SD_BLOCK_DEVICE_ERROR_NONE) write_failed = true;
}

// Write the parked chunk, if any. Returns false once a parked write has failed.
static bool usb_mass_flush(void) {
  if (chunk_state == CHUNK_WRITE_PENDING) {
    chunk_state = CHUNK_EMPTY;
    // For a write elsewhere the driver ends the open one too, but it takes the
    // card's answer as a reason to try again, and says that all is well
    if (write_open && chunk_lba != write_next) usb_mass_end_write();
    write_next = chunk_lba + chunk_sectors;
    DRESULT dr = disk_write(0, chunk_buf, chunk_lba, chunk_sectors);
    write_open = true;
    write_open_at = time_us_32();
    if (dr != RES_OK) {
      DPRINTF("ERROR: deferred write of %lu sectors at %lu failed\n",
              (unsigned long)chunk_sectors, (unsigned long)chunk_lba);
      write_failed = true;
    }
  }
  return !write_failed;
}

// Nothing of the host's left on the way, and the card's word that it is stored.
static bool usb_mass_sync(void) {
  usb_mass_flush();
  usb_mass_end_write();
  return !write_failed;
}

void usb_mass_poll(void) {
  usb_mass_flush();
  // A card left with a write open does not answer after a reset of the board,
  // only after a power cycle: don't leave it so when the host stops writing
  if (write_open && time_us_32() - write_open_at > USB_MASS_WRITE_IDLE_US) {
    usb_mass_sync();
  }
  if (!read_ahead_wanted) return;
  read_ahead_wanted = false;
  if (read_ahead_lba >= sz_drv) return;

  uint32_t sectors = sizeof(chunk_buf) / sz_sect;
  if (sectors > sz_drv - read_ahead_lba) sectors = sz_drv - read_ahead_lba;
  usb_mass_activity_begin();
  if (usb_mass_read(chunk_buf, read_ahead_lba, sectors) == RES_OK) {
    chunk_state = CHUNK_READ_AHEAD;
    chunk_lba = read_ahead_lba;
    chunk_sectors = sectors;
  }
}

static int32_t usb_mass_read_chunked(uint8_t lun, uint32_t lba, uint32_t offset,
                                     void *buffer, uint32_t bufsize) {
  if (bufsize == 0) return 0;
  if (!usb_mass_range_valid(lba, offset, bufsize)) {
    tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x21, 0x00);
    return -1;
  }

  usb_mass_activity_begin();
  usb_mass_flush();
  // The read would end the open write, and take the card's answer to it
  if (write_open) usb_mass_end_write();

  if (usb_mass_chunk_aligned(offset, bufsize)) {
    uint32_t first = lba + (offset / sz_sect);
    uint32_t sectors = bufsize / sz_sect;
    // Only a full chunk hints at a sequential stream worth reading ahead.
    read_ahead_wanted = (bufsize == sizeof(chunk_buf));
    read_ahead_lba = first + sectors;
    if (chunk_state == CHUNK_READ_AHEAD && chunk_lba == first &&
        sectors <= chunk_sectors) {
      memcpy(buffer, chunk_buf, bufsize);
      chunk_state = CHUNK_EMPTY;
      return (int32_t)bufsize;
    }
  }

  uint32_t current_lba = lba + (offset / sz_sect);
  uint32_t sector_offset = offset % sz_sect;
  uint32_t remaining = bufsize;
  uint8_t *dst = (uint8_t *)buffer;
  DRESULT res;

  if (sector_offset != 0) {
    uint32_t chunk =
        remaining < (sz_sect - sector_offset) ? remaining : (sz_sect - sector_offset);
    res = disk_read(0, msc_sector_buf, current_lba, 1);
    if (res != RES_OK) {
      tud_msc_set_sense(lun, SCSI_SENSE_MEDIUM_ERROR, 0x11, 0x00);
      usb_mass_activity_end();
      return -1;
    }

    memcpy(dst, msc_sector_buf + sector_offset, chunk);
    dst += chunk;
    remaining -= chunk;
    current_lba++;
  }

  if (remaining >= sz_sect) {
    uint32_t full_sectors = remaining / sz_sect;
    res = usb_mass_read(dst, current_lba, full_sectors);
    if (res != RES_OK) {
      tud_msc_set_sense(lun, SCSI_SENSE_MEDIUM_ERROR, 0x11, 0x00);
      usb_mass_activity_end();
      return -1;
    }

    uint32_t bytes_read = full_sectors * sz_sect;
    dst += bytes_read;
    remaining -= bytes_read;
    current_lba += full_sectors;
  }

  if (remaining > 0) {
    res = disk_read(0, msc_sector_buf, current_lba, 1);
    if (res != RES_OK) {
      tud_msc_set_sense(lun, SCSI_SENSE_MEDIUM_ERROR, 0x11, 0x00);
      usb_mass_activity_end();
      return -1;
    }

    memcpy(dst, msc_sector_buf, remaining);
  }

  usb_mass_activity_end();
  return (int32_t)bufsize;
}

static int32_t usb_mass_write_chunked(uint8_t lun, uint32_t lba,
                                      uint32_t offset, uint8_t *buffer,
                                      uint32_t bufsize) {
  if (bufsize == 0) return 0;
  if (!usb_mass_range_valid(lba, offset, bufsize)) {
    tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x21, 0x00);
    return -1;
  }

  usb_mass_activity_begin();
  // The driver always refuses to write the card's last sector. Not parked, it
  // fails that write only, and not every later one: the card is healthy
  bool last = lba + (offset + bufsize + sz_sect - 1) / sz_sect >= sz_drv;
  bool park = !last && usb_mass_chunk_aligned(offset, bufsize);
  usb_mass_flush();
  if (!park && write_open) usb_mass_end_write();
  if (write_failed) {
    tud_msc_set_sense(lun, SCSI_SENSE_MEDIUM_ERROR, 0x0C, 0x00);
    return -1;
  }
  chunk_state = CHUNK_EMPTY;
  read_ahead_wanted = false;
  host_wrote = true;

  if (park) {
    // TinyUSB reuses its buffer for the next chunk as soon as this returns.
    memcpy(chunk_buf, buffer, bufsize);
    chunk_state = CHUNK_WRITE_PENDING;
    chunk_lba = lba + (offset / sz_sect);
    chunk_sectors = bufsize / sz_sect;
    return (int32_t)bufsize;
  }

  uint32_t current_lba = lba + (offset / sz_sect);
  uint32_t sector_offset = offset % sz_sect;
  uint32_t remaining = bufsize;
  uint8_t *src = buffer;
  DRESULT res;

  if (sector_offset != 0) {
    uint32_t chunk =
        remaining < (sz_sect - sector_offset) ? remaining : (sz_sect - sector_offset);
    res = disk_read(0, msc_sector_buf, current_lba, 1);
    if (res != RES_OK) {
      tud_msc_set_sense(lun, SCSI_SENSE_MEDIUM_ERROR, 0x0C, 0x00);
      usb_mass_activity_end();
      return -1;
    }

    memcpy(msc_sector_buf + sector_offset, src, chunk);
    res = disk_write(0, msc_sector_buf, current_lba, 1);
    if (res != RES_OK) {
      tud_msc_set_sense(lun, SCSI_SENSE_MEDIUM_ERROR, 0x0C, 0x00);
      usb_mass_activity_end();
      return -1;
    }

    src += chunk;
    remaining -= chunk;
    current_lba++;
  }

  if (remaining >= sz_sect) {
    uint32_t full_sectors = remaining / sz_sect;
    res = disk_write(0, src, current_lba, full_sectors);
    if (res != RES_OK) {
      tud_msc_set_sense(lun, SCSI_SENSE_MEDIUM_ERROR, 0x0C, 0x00);
      usb_mass_activity_end();
      return -1;
    }

    uint32_t bytes_written = full_sectors * sz_sect;
    src += bytes_written;
    remaining -= bytes_written;
    current_lba += full_sectors;
  }

  if (remaining > 0) {
    res = disk_read(0, msc_sector_buf, current_lba, 1);
    if (res != RES_OK) {
      tud_msc_set_sense(lun, SCSI_SENSE_MEDIUM_ERROR, 0x0C, 0x00);
      usb_mass_activity_end();
      return -1;
    }

    memcpy(msc_sector_buf, src, remaining);
    res = disk_write(0, msc_sector_buf, current_lba, 1);
    if (res != RES_OK) {
      tud_msc_set_sense(lun, SCSI_SENSE_MEDIUM_ERROR, 0x0C, 0x00);
      usb_mass_activity_end();
      return -1;
    }
  }

  usb_mass_activity_end();
  return (int32_t)bufsize;
}

bool usb_mass_get_mounted(void) { return mounted && !ejected; }

bool usb_mass_card_changed(void) {
  if (!host_wrote || usb_mass_get_mounted()) return false;
  host_wrote = false;
  return true;
}

bool usb_mass_init() {
  DPRINTF("CFG_TUD_MAX_SPEED: %d\n", CFG_TUD_MAX_SPEED);
  return usb_mass_start();
}

bool usb_mass_start(void) {
  // Init USB
  DPRINTF("Init USB\n");
  ejected = false;
  mounted = false;
  chunk_state = CHUNK_EMPTY;
  read_ahead_wanted = false;
  write_failed = false;
  // With every drive turned off nothing has started the card driver yet
  disk_initialize(0);
  // init device stack on configured roothub port
  bool ok = tud_init(BOARD_TUD_RHPORT);
  if (!ok) {
    DPRINTF("ERROR: TinyUSB init failed\n");
    return false;
  }

  // Turn on the LED
#ifdef BLINK_H
  blink_on();
#endif

  return ok;
}

void usb_mass_stop(void) {
  usb_mass_sync();
  mounted = false;
  // tud_disconnect() is not enough: tud_init() does nothing while TinyUSB
  // believes that it is running, and the next cable would find no drive
  tud_deinit(BOARD_TUD_RHPORT);
}

//--------------------------------------------------------------------+
// Device callbacks
//--------------------------------------------------------------------+

// Invoked when device is mounted
void tud_mount_cb(void) {
  DPRINTF("Device mounted\n");
  mounted = true;
}

// Invoked when device is unmounted
void tud_umount_cb(void) {
  DPRINTF("Device unmounted\n");
  mounted = false;
}

// Invoked when usb bus is suspended
// remote_wakeup_en : if host allow us  to perform remote wakeup
// Within 7ms, device must draw an average of current less than 2.5 mA from bus
void tud_suspend_cb(bool remote_wakeup_en) {
  (void)remote_wakeup_en;
  DPRINTF("Device suspended\n");
  mounted = false;
  //  blink_interval_ms = BLINK_SUSPENDED;
}

// Invoked when usb bus is resumed
void tud_resume_cb(void) {
  DPRINTF("Device resumed\n");
  mounted = true;
  //  blink_interval_ms = BLINK_MOUNTED;
}

// Invoked when received SCSI_CMD_INQUIRY
// Application fill vendor id, product id and revision with string up to 8, 16,
// 4 characters respectively
void tud_msc_inquiry_cb(uint8_t lun, uint8_t vendor_id[8],
                        uint8_t product_id[16], uint8_t product_rev[4]) {
  (void)lun;

  const char vid[] = "SidecarT";
  const char pid[] = "MultideviceMass";
  const char rev[] = RELEASE_VERSION;

  memcpy(vendor_id, vid, strlen(vid));
  memcpy(product_id, pid, strlen(pid));
  memcpy(product_rev, rev, strlen(rev));

  DPRINTF("Inquiry\n");
}

// Invoked when received Test Unit Ready command.
// return true allowing host to read/write this LUN e.g SD card inserted
bool tud_msc_test_unit_ready_cb(uint8_t lun) {
  (void)lun;

  // RAM disk is ready until ejected
  if (ejected) {
    // Additional Sense 3A-00 is NOT_FOUND
    tud_msc_set_sense(lun, SCSI_SENSE_NOT_READY, 0x3a, 0x00);
    return false;
  }

  return true;
}

// Invoked when received SCSI_CMD_READ_CAPACITY_10 and
// SCSI_CMD_READ_FORMAT_CAPACITY to determine the disk size Application update
// block count and block size
void __not_in_flash_func(tud_msc_capacity_cb)(uint8_t lun,
                                              uint32_t *block_count,
                                              uint16_t *block_size) {
  (void)lun;

  DPRINTF("Capacity\n");
  *block_count = 0;  // no card, for TinyUSB, unless it answers
  *block_size = 0;
  BYTE pdrv = 0;
  usb_mass_sync();
  LBA_t sectors = 0;  // 64 bits: sz_drv has no room for it
  DRESULT dr = disk_ioctl(pdrv, GET_SECTOR_COUNT, &sectors);
  sz_drv = (DWORD)sectors;
  if (dr != RES_OK) {
    DPRINTF("disk_ioctl GET_SECTOR_COUNT failed: %d\n", dr);
    return;
  }
  DPRINTF("Sector count: %lu\n", sz_drv);
#if FF_MAX_SS != FF_MIN_SS
  dr = disk_ioctl(pdrv, GET_SECTOR_SIZE, (UINT)&sz_sect);
  if (dr != RES_OK) {
    DPRINTF("disk_ioctl GET_SECTOR_SIZE failed: %d\n", dr);
    return;
  }
#else
  sz_sect = FF_MAX_SS;
#endif
  DPRINTF("Sector size: %u\n", sz_sect);

  *block_count = sz_drv;
  *block_size = sz_sect;
}

// Invoked when received Start Stop Unit command
// - Start = 0 : stopped power mode, if load_eject = 1 : unload disk storage
// - Start = 1 : active mode, if load_eject = 1 : load disk storage
bool __not_in_flash_func(tud_msc_start_stop_cb)(uint8_t lun,
                                                uint8_t power_condition,
                                                bool start, bool load_eject) {
  (void)lun;
  (void)power_condition;

  DPRINTF("Start/Stop Unit\n");

  if (load_eject) {
    if (start) {
      // load disk storage
      DPRINTF("LOAD DISK STORAGE\n");
      ejected = false;
    } else {
      // unload disk storage
      DPRINTF("UNLOAD DISK STORAGE\n");
      if (!usb_mass_sync()) {
        tud_msc_set_sense(lun, SCSI_SENSE_MEDIUM_ERROR, 0x0C, 0x00);
        return false;
      }
      ejected = true;
    }
  }

  return true;
}

// Callback invoked when received READ10 command.
// Copy disk's data to buffer (up to bufsize) and return number of copied bytes.
int32_t tud_msc_read10_cb(uint8_t lun, uint32_t lba, uint32_t offset,
                          void *buffer, uint32_t bufsize) {
  return usb_mass_read_chunked(lun, lba, offset, buffer, bufsize);
}

bool tud_msc_is_writable_cb(uint8_t lun) {
  (void)lun;
  return !USBDRIVE_READ_ONLY;
}

int32_t tud_msc_write10_cb(uint8_t lun, uint32_t lba, uint32_t offset,
                           uint8_t *buffer, uint32_t bufsize) {
  return usb_mass_write_chunked(lun, lba, offset, buffer, bufsize);
}

// Callback invoked when received an SCSI command not in built-in list below
// - READ_CAPACITY10, READ_FORMAT_CAPACITY, INQUIRY, MODE_SENSE6, REQUEST_SENSE
// - READ10 and WRITE10 has their own callbacks
int32_t tud_msc_scsi_cb(uint8_t lun, uint8_t const scsi_cmd[16], void *buffer,
                        uint16_t bufsize) {
  // read10 & write10 has their own callback and MUST not be handled here

  DPRINTF("SCSI Cmd %02X\n", scsi_cmd[0]);

  void const *response = NULL;
  int32_t resplen = 0;

  // most scsi handled is input
  bool in_xfer = true;

  switch (scsi_cmd[0]) {
    case SCSI_CMD_PREVENT_ALLOW_MEDIUM_REMOVAL:
      // Host is about to read/write etc ... better not to disconnect disk
      resplen = 0;
      break;
    case USB_MASS_SCSI_SYNCHRONIZE_CACHE:
      if (usb_mass_sync()) {
        resplen = 0;
      } else {
        tud_msc_set_sense(lun, SCSI_SENSE_MEDIUM_ERROR, 0x0C, 0x00);
        resplen = -1;
      }
      break;
    default:
      // Set Sense = Invalid Command Operation
      tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x20, 0x00);

      // negative means error -> tinyusb could stall and/or response with failed
      // status
      resplen = -1;
      break;
  }

  // return resplen must not larger than bufsize
  if (resplen > bufsize) resplen = bufsize;

  if (response && (resplen > 0)) {
    if (in_xfer) {
      memcpy(buffer, response, (size_t)resplen);
    } else {
      // SCSI output
    }
  }

  return (int32_t)resplen;
}
