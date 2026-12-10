CFLAGS = -std=c11 -Wall -Wextra -I. -I../../src/c
test: amounts_test
	./amounts_test
amounts_test: amounts_test.c ../../src/c/amounts.c ../../src/c/util.c
	$(CC) $(CFLAGS) -o $@ $^
clean:
	rm -f amounts_test
.PHONY: test clean
