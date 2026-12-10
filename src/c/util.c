#include "app.h"

void utf8_copy(char *dst, const char *src, size_t size) {
  size_t n = 0;
  if (size == 0) {
    return;
  }
  while (src[n] && n < size - 1) {
    n++;
  }
  // Step back if the cut lands inside a multi-byte character
  if (src[n]) {
    while (n > 0 && ((uint8_t)src[n] & 0xC0) == 0x80) {
      n--;
    }
  }
  memcpy(dst, src, n);
  dst[n] = '\0';
}
