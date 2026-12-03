// ============================================================================
//  mail_config.h  -  Camera options and the SMTP certificate
//
//  The sender e-mail account (MAIL_SMTP_*) is in user_config.h.
// ============================================================================
#pragma once
#include "user_config.h"

// Root certificate of the SMTP server (PEM). Empty = the connection is
// encrypted, but the server certificate is not checked.
#define MAIL_ROOT_CA        ""

// ---- Camera (SC2356 / SC202CS, 1280 x 720) --------------------------------
// 1 = camera + e-mail compiled in (needs the "esp32" boards package 3.3.11 or
// newer: it brings the ESP_Video library). 0 = without camera (older packages).
#ifndef CAM_ENABLE
#define CAM_ENABLE              1
#endif
// Default picture turn (0, 90, 180 or 270 deg clockwise) for each orientation.
// It can be changed on the device: Alarm page > gear > Photo rotation (saved),
// check it with "Send photo now". Settings > Display > Rotation 180 deg is
// added automatically.
#define CAM_ROTATION_LANDSCAPE  0       // Settings > Display > Orientation: Landscape
#define CAM_ROTATION_PORTRAIT   270     //                                   Portrait
#define CAM_JPEG_QUALITY        80      // 1..100
#define CAM_SETTLE_MS           2000    // exposure / white balance: at least this long before the photo,
#define CAM_SETTLE_MAX_MS       7000    // then until brightness / colour are steady, at most this long
#define CAM_SOFT_WB             100     // own white balance against the green tint, % (0 = off)
