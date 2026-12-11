
############ CAPS WORD ############
# read more here https://docs.qmk.fm/features/caps_word, but it may relates to COMMAND_ENABLE = no, already disabled by default so no conflict here.
CAPS_WORD_ENABLE = yes
TRI_LAYER_ENABLE = yes
LEADER_ENABLE = yes


########### VIA VIAL ###########

VIA_ENABLE = yes
VIAL_ENABLE = yes
VIAL_INSECURE = yes
VIAL_ENCODERS_ENABLE = yes
VIAL_KEYBOARD_UID = {0x3D,0xB5,0x72,0xE1,0x4F,0xA8,0x26,0xC9}
VIAL_USER_CONFIG_ENABLE = yes

QMK_SETTINGS = yes
COMBO_ENABLE = yes
TAP_DANCE_ENABLE = yes
KEY_OVERRIDE_ENABLE = yes
########### PLUS ###########

# macOS dual-mode: mouse fallback for non-PTP hosts (macOS/Linux)
POINTING_DEVICE_ENABLE = yes
POINTING_DEVICE_DRIVER = digitizer

# sofleplus2legendaryrgb: no trackpad_rdy_rst.c — GP13/GP14 are the disc's DIP inputs on this
# board and config.h does not define DIGITIZER_MOTION_PIN (see the RDY/RST note
# there). Timed polling at DIGITIZER_TASK_THROTTLE_MS instead.

# v5.12: picture / GIF for the OLED, uploaded by Vial
SRC += quantum/oled_picture.c

########### CONSOLE ###########
# Overrides CONSOLE_ENABLE = yes in sofleplus2/rules.mk, for this keymap only.
# The console was only ever read by the phantom probe, which is not in this
# build, and it costs a USB interface (.4 in the six-interface map). On the
# Debian client's dmesg the interfaces that failed to bind were always the
# last-probed ones, so one fewer is strictly less exposure. Set back to yes if
# you ever need hid_listen output from a client's board.
CONSOLE_ENABLE = no

########### OS DETECTION ###########
# OS_DETECTION_ENABLE stays ON -- the keymap depends on it: get_effective_os_detection(),
# the OS_DETECTION_TOGGLE keycode and the EEPROM-persisted toggle at 0x0FB3.
# It is OS_DETECTION_KEYBOARD_RESET (config.h) that is disabled, and that is the
# one that caused the Windows reboots and Linux enumeration failures.
OS_DETECTION_ENABLE = yes

########### DIP SWITCH ###########
DIP_SWITCH_ENABLE = yes

########### VIAL 0.7.4 ###########
REPEAT_KEY_ENABLE = yes
LAYER_LOCK_ENABLE = yes

# v5.13: the OddlyRight/XCMKB lighting effects (keyboards/xcmkb/rgb_matrix_kb.inc)
RGB_MATRIX_CUSTOM_KB = yes
