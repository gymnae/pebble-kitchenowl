// Host test for the amount suggestions and UTF-8 copying: make -C test/c
#include <assert.h>
#include "../../src/c/amounts.h"

static void expect(const char *desc, int n, const char *labels[], const char *values[]) {
  Amount out[MAX_AMOUNTS];
  int got = amounts_suggest(desc, out);
  if (got != n) { printf("'%s': %d suggestions, expected %d\n", desc, got, n); exit(1); }
  for (int i = 0; i < n; i++) {
    if (strcmp(out[i].label, labels[i]) || strcmp(out[i].value, values[i])) {
      printf("'%s' #%d: %s -> %s, expected %s -> %s\n", desc, i, out[i].label, out[i].value, labels[i], values[i]);
      exit(1);
    }
  }
}

int main(void) {
  expect("", 6, (const char *[]){"1", "2", "3", "200g", "500g", "500ml"},
         (const char *[]){"1", "2", "3", "200g", "500g", "500ml"});
  expect("2", 4, (const char *[]){"+1", "+2", "+5", "+10"}, (const char *[]){"3", "4", "7", "12"});
  expect("ca. 3 Stück", 4, (const char *[]){"+1", "+2", "+5", "+10"},
         (const char *[]){"ca. 4 Stück", "ca. 5 Stück", "ca. 8 Stück", "ca. 13 Stück"});
  expect("500g", 3, (const char *[]){"+10", "+100", "+500"}, (const char *[]){"510g", "600g", "1000g"});
  expect("bio", 0, NULL, NULL);

  char buf[6];
  utf8_copy(buf, "Käsekuchen", sizeof(buf));
  assert(strcmp(buf, "Käse") == 0);   // 5 bytes fit, "K ä s e" = 5 bytes
  utf8_copy(buf, "aaaaä", sizeof(buf));
  assert(strcmp(buf, "aaaa") == 0);   // does not cut "ä" in half
  puts("amounts_test: ok");
  return 0;
}
