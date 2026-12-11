#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PROTO_SYNC_BYTE (0xAA)

#define PROTO_CRC_INIT (0xFF)
#define PROTO_CRC_XOR (0xFF)
#define PROTO_CRC_MAGIC_CHECK (0xC4)

// Frame layout:
// [sync] [twist] [crc]
// sync is equal to PROTO_SYNC_BYTE to align frames (1 byte)
// twist is a Twist_t type which contains vx, vy, and w movement targets for the rover (3 bytes)
// crc is the 8-bit crc value calculated over the rest of the frame (1 byte)

enum {
    PROTO_FRAME_LEN = 5,
    PROTO_OFF_SYNC = 0,
    PROTO_OFF_VX = 1,
    PROTO_OFF_VY = 2,
    PROTO_OFF_W = 3,
    PROTO_OFF_CRC = 4
};

typedef struct {
    int8_t vx;
    int8_t vy;
    int8_t w;
} Twist_t;

// nRF -> UART
// buf must be at least PROTO_FRAME_LEN bytes long (checked with assert)
void proto_pack(uint8_t *buf, const size_t buf_len, const Twist_t twist);

// UART -> STM32
bool proto_unpack(const uint8_t *buf, const size_t buf_len, Twist_t *twist);

#ifdef __cplusplus
}
#endif