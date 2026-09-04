# Host-side C tests for the pure-C firmware modules (no Pico SDK).
# Usage:
#   make          # build + run all host tests
#   make clean

CC      ?= cc
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra -Werror -Wno-error=unused-parameter
LDLIBS  ?= -lm

TESTS   := test_coulomb_count test_ocv_interp test_faults

.PHONY: all run clean
all: run

run: $(TESTS)
	@rc=0; for t in $(TESTS); do echo "== ./$$t =="; ./$$t || rc=1; done; exit $$rc

test_coulomb_count: test_coulomb_count.c ../../firmware/src/coulomb_count.c ../../firmware/src/coulomb_count.h
	$(CC) $(CFLAGS) -o $@ test_coulomb_count.c $(LDLIBS)

test_ocv_interp: test_ocv_interp.c ../../firmware/src/ocv.c ../../firmware/src/ocv.h
	$(CC) $(CFLAGS) -o $@ test_ocv_interp.c $(LDLIBS)

test_faults: test_faults.c ../../firmware/src/faults.c ../../firmware/src/faults.h
	$(CC) $(CFLAGS) -o $@ test_faults.c $(LDLIBS)

clean:
	rm -f $(TESTS)
