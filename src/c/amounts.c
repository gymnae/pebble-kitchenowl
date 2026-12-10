#include "amounts.h"

static const char *const EMPTY_AMOUNTS[] = {"1", "2", "3", "200g", "500g", "500ml"};

static bool prv_is_digit(char c) {
  return c >= '0' && c <= '9';
}

int amounts_suggest(const char *desc, Amount out[MAX_AMOUNTS]) {
  if (!desc || !desc[0]) {
    for (int i = 0; i < 6; i++) {
      utf8_copy(out[i].label, EMPTY_AMOUNTS[i], sizeof(out[i].label));
      utf8_copy(out[i].value, EMPTY_AMOUNTS[i], sizeof(out[i].value));
    }
    return 6;
  }

  // First run of digits
  const char *start = desc;
  while (*start && !prv_is_digit(*start)) {
    start++;
  }
  if (!*start) {
    return 0;
  }
  const char *end = start;
  int32_t number = 0;
  while (prv_is_digit(*end)) {
    if (number < 100000000) {
      number = number * 10 + (*end - '0');
    }
    end++;
  }

  static const int32_t SMALL[] = {1, 2, 5, 10};
  static const int32_t LARGE[] = {10, 100, 500};
  const int32_t *steps = number < 10 ? SMALL : LARGE;
  const int n = number < 10 ? 4 : 3;
  const int prefix_len = start - desc;
  for (int i = 0; i < n; i++) {
    char buf[DESC_LEN + 12];
    snprintf(out[i].label, sizeof(out[i].label), "+%d", (int)steps[i]);
    snprintf(buf, sizeof(buf), "%.*s%d%s", prefix_len, desc, (int)(number + steps[i]), end);
    utf8_copy(out[i].value, buf, sizeof(out[i].value));
  }
  return n;
}
