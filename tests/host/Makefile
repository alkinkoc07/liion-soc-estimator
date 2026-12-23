# Host-side C tests for the pure-C firmware modules (no Pico SDK).
# Usage:
#   make          # build + run all host tests
#   make clean

CC      ?= cc
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra -Werror -Wno-error=unused-parameter
LDLIBS  ?= -lm

TESTS   := test_coulomb_count test_ocv_interp test_faults test_soc_estimator test_tx_ring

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

test_soc_estimator: test_soc_estimator.c ../../firmware/src/soc_estimator.c ../../firmware/src/soc_estimator.h ../../firmware/src/coulomb_count.c ../../firmware/src/ocv.c ../../firmware/src/filter.c ../../firmware/src/cells.h
	$(CC) $(CFLAGS) -o $@ test_soc_estimator.c $(LDLIBS)

test_tx_ring: test_tx_ring.c ../../firmware/src/tx_ring.h
	$(CC) $(CFLAGS) -o $@ test_tx_ring.c $(LDLIBS)

clean:
	rm -f $(TESTS)
