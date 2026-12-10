// Minimal stand-in for the SDK header, to compile pure logic (amounts.c, util.c) on the host.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define PBL_DISPLAY_WIDTH 144
#define PBL_IF_COLOR_ELSE(a, b) (a)
typedef struct { uint8_t argb; } GColor;
