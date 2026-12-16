/* FINGERPAINT for the FM-1 – the app's half of the contract with the fm1-base platform.
 * SPDX-License-Identifier: MIT – Copyright (c) 2026 Evan (ewlusky). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "FINGERPAINT"
#define APP_SPLASH_RGB RGB(255, 110, 150)
#define APP_BLOCK 128u                   /* frames per audio block: 2.9 ms at 44.1 kHz. 256 (5.8 ms) until 1.6: a touch is
                                            heard a block and a half later on average, now 4.4 ms instead of 8.7 */
#define APP_TOUCH                        /* velocity and pressure from the keys */
#define APP_BTDEV                        /* the pad over Bluetooth MIDI */
#define APP_USB_HOST_NAME                /* the pad's name when it is on the USB port */
#define APP_CANVAS_PX (240u * 32u)       /* the screen is drawn in strips of at most this many pixels */
#define APP_BLE_AT_BOOT (!fa_ble_off())  /* Bluetooth at power-on: as SETUP left it */
int fa_ble_off(void);
#define APP_OVERLOAD                     /* a block that took too long: one voice fewer */
void app_overload(void);
#define APP_LOG                          /* the development readout (F0 7D 4C 47 F7): the load, the voices, the last keep */
void app_log(void (*line)(const char *t));
#define FM1B_UAC_DEEP 1                  /* 1.6: the USB recording keeps a block more in hand. FINGERPAINT's blocks take 46 to
                                            64 % of their time (measured), and past about 40 % the plain ring ran dry: the
                                            first seconds of a recording crackled. A block more latency on the recording */
#define FM1B_ERASE_SLICED 1              /* 1.6: keeping the loops (SAVE held) erases the flash in windows of about 1 ms with
                                            the sound on between them, instead of one 17 ms silence a sector (fm1-base's
                                            sliced erase, beta; a flash part that will not pause its erase gets one window,
                                            silenced, as before) */

/* the store: the settings, the panel calibration (the platform's), Bluetooth's address and pairings */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BLE, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u}

/* (1.6) backups to a computer: fm1-base's companion services (fm1.toml companion = true; its docs/COMPANION.md, the
 * site's /fm1/companion/ page, tools/fm1_companion.py) give a computer two files, "settings" (the store's object) and
 * "loops" (what SAVE held kept), to keep and to put back (app.c: the computer's files) */
#define APP_FILE_OBJS {{OBJ_SETTINGS, PLAT_FK_SETTINGS, PLAT_FF_READ | PLAT_FF_WRITE, "settings"}}
void app_file_changed(uint32_t obj);
#define APP_FILES
int app_file(uint32_t i, plat_file_info_t *f);
int app_file_read(uint32_t i, uint32_t off, uint8_t *dst, uint32_t n);
int app_file_begin(uint32_t i, uint32_t size);
int app_file_write(uint32_t i, uint32_t off, const uint8_t *src, uint32_t n);
int app_file_commit(uint32_t i, uint32_t size, uint32_t crc);
int app_file_delete(uint32_t i);
int app_file_busy(void);

/* the contract: the platform calls these */
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);
#define APP_TICK                         /* the keys and the loop buttons, read every millisecond (app.c) */
void app_tick(void);

/* the host simulator: the app's own checks (the "expect" of the scripts in tests/), and what its "reboot" forgets */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
#define APP_HOST_REBOOT
void app_host_reboot(void);
#define APP_HOST_CMD
int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d);
