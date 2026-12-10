// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <stdint.h>
#include <stdbool.h>

/* A picture or animation for the OLED, uploaded by Vial (VIALRGB 0x56) and kept in the
 * RP2040's flash, just below the wear-leveling EEPROM. Firmware updates and EEPROM
 * resets leave it alone. Raw OLED layout: 32 bytes per row, `rows` rows per frame.
 *
 * With OLED_TWO_SCREENS (config.h) there are two, for the left (side 0) and the right
 * screen (side 1), each in its own 64 KB; otherwise only side 0.
 *
 * Both halves keep a copy of everything: the master passes every page on, so it does not
 * matter which half the USB cable is in. The keymap needs OLED_PICTURE_SYNC in
 * SPLIT_TRANSACTION_IDS_USER, and calls oled_picture_init() from keyboard_post_init_user()
 * and oled_picture_task() from housekeeping_task_user().
 *
 * The protocol is in vialrgb.h. Nothing here writes outside its own flash. */

#define OLED_PICTURE_AREA_SIZE 0x10000u /* 64 KB */
#ifdef OLED_TWO_SCREENS
#    define OLED_PICTURE_SIDES 2u
#else
#    define OLED_PICTURE_SIDES 1u
#endif
#define OLED_PICTURE_ROW_BYTES 32u      /* portrait OLED, 32 px wide */
#define OLED_PICTURE_MAX_ROWS 16u

void oled_picture_init(void);
void oled_picture_task(void);

/* 0x56 GET: fills the status (16 bytes) */
void oled_picture_status(uint8_t side, uint8_t *out);
/* 0x56 SET: op + arguments, 30 bytes */
void oled_picture_command(const uint8_t *msg);

/* Number of frames stored, 0 = no picture (or one is being uploaded) */
uint16_t oled_picture_frames(uint8_t side);
uint8_t  oled_picture_rows(uint8_t side);
/* Frame data in flash, oled_picture_rows(side) * 32 bytes. frame < oled_picture_frames(side) */
const uint8_t *oled_picture_frame(uint8_t side, uint16_t frame);
