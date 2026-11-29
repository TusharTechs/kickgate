# Kickgate build. Target binaries need the QNX SDP 8.0 environment (qcc); on macOS run
# `tools/sdp-shell.sh make` to build inside the x86_64 container. Host tests need only cc.
#
#   make            QNX x86_64 binaries into out/x86_64/
#   make ARCH=aarch64le
#   make test-host  OS-independent unit tests with the host compiler

ARCH    ?= x86_64
OUT     := out/$(ARCH)
CC      := qcc -Vgcc_nto$(ARCH)
CFLAGS  := -std=gnu11 -O2 -g -Wall -Wextra -Werror -Wshadow -Wconversion -Wno-sign-conversion \
           -Ilib/qwdt/include -Ilib/kgate/include -Ikickgated
AR      := nto$(ARCH)-ar

QWDT_SRC  := lib/qwdt/src/backend_i6300esb.c lib/qwdt/src/backend_soft.c lib/qwdt/src/qwdt_registry.c lib/qwdt/src/qwdt_client.c
KGATE_SRC := lib/kgate/src/kgate.c lib/kgate/src/kgreport.c

BINS := $(OUT)/qwdtd $(OUT)/wdtctl $(OUT)/kickgated $(OUT)/kgctl $(OUT)/station-svc $(OUT)/hbkick $(OUT)/kgwebd \
        $(OUT)/logpack $(OUT)/confd $(OUT)/confq

all: $(BINS)

$(OUT):
	mkdir -p $@

$(OUT)/libqwdt.a: $(QWDT_SRC) lib/qwdt/include/qwdt/qwdt.h | $(OUT)
	rm -f $@ $(OUT)/qwdt_*.o
	for f in $(QWDT_SRC); do $(CC) $(CFLAGS) -c $$f -o $(OUT)/qwdt_$$(basename $$f .c).o || exit 1; done
	$(AR) rcs $@ $(OUT)/qwdt_*.o

$(OUT)/libkgate.a: $(KGATE_SRC) lib/kgate/include/kgate/kgate.h lib/kgate/include/kgate/kgreport.h | $(OUT)
	rm -f $@ $(OUT)/kgate*.o
	for f in $(KGATE_SRC); do $(CC) $(CFLAGS) -c $$f -o $(OUT)/kgate_$$(basename $$f .c).o || exit 1; done
	$(AR) rcs $@ $(OUT)/kgate_*.o

# demo workloads for testing the culprit scan (they do nothing useful)
$(OUT)/logpack: services/demo-load/logpack.c | $(OUT)
	$(CC) $(CFLAGS) -o $@ $<
$(OUT)/confd: services/demo-load/confd.c | $(OUT)
	$(CC) $(CFLAGS) -o $@ $<
$(OUT)/confq: services/demo-load/confq.c | $(OUT)
	$(CC) $(CFLAGS) -o $@ $<

$(OUT)/kgwebd: services/kgwebd/kgwebd.c $(OUT)/libkgate.a
	$(CC) $(CFLAGS) -o $@ $< $(OUT)/libkgate.a -lsocket

$(OUT)/qwdtd: drivers/qwdtd/qwdtd.c $(OUT)/libqwdt.a
	$(CC) $(CFLAGS) -o $@ $< $(OUT)/libqwdt.a -lpci -lsecpol

$(OUT)/wdtctl: tools/wdtctl/wdtctl.c $(OUT)/libqwdt.a
	$(CC) $(CFLAGS) -o $@ $< $(OUT)/libqwdt.a

$(OUT)/kickgated: kickgated/kickgated.c kickgated/ladder.c kickgated/record.c kickgated/culprit.c kickgated/culprit_pick.c kickgated/culprit.h kickgated/culprit_pick.h kickgated/record.h kickgated/ladder.h $(OUT)/libqwdt.a
	$(CC) $(CFLAGS) -o $@ kickgated/kickgated.c kickgated/ladder.c kickgated/record.c kickgated/culprit.c kickgated/culprit_pick.c $(OUT)/libqwdt.a -lsecpol

$(OUT)/kgctl: tools/kgctl/kgctl.c $(OUT)/libkgate.a
	$(CC) $(CFLAGS) -o $@ $< $(OUT)/libkgate.a

$(OUT)/station-svc: services/station/station-svc.c $(OUT)/libkgate.a
	$(CC) $(CFLAGS) -o $@ $< $(OUT)/libkgate.a

$(OUT)/hbkick: services/hbkick/hbkick.c $(OUT)/libqwdt.a
	$(CC) $(CFLAGS) -o $@ $< $(OUT)/libqwdt.a

HOSTCC ?= cc
test-host:
	mkdir -p out/host
	$(HOSTCC) -std=c11 -Wall -Wextra -Werror -Ikickgated -o out/host/test_ladder tests/host/test_ladder.c kickgated/ladder.c
	out/host/test_ladder
	$(HOSTCC) -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -Ilib/kgate/include -o out/host/test_report tests/host/test_report.c lib/kgate/src/kgreport.c
	out/host/test_report
	$(HOSTCC) -std=c11 -Wall -Wextra -Werror -Ikickgated -o out/host/test_culprit tests/host/test_culprit.c kickgated/culprit_pick.c
	out/host/test_culprit
	python3 tests/host/test_oracle_mcp.py
	python3 tests/host/test_operator_mcp.py

# Host tests again under AddressSanitizer and UndefinedBehaviorSanitizer.
SAN := -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -g -O1
test-sanitize:
	mkdir -p out/san
	$(HOSTCC) -std=c11 $(SAN) -Wall -Wextra -Werror -Ikickgated -o out/san/test_ladder tests/host/test_ladder.c kickgated/ladder.c
	out/san/test_ladder
	$(HOSTCC) -std=c11 -D_POSIX_C_SOURCE=200809L $(SAN) -Wall -Wextra -Werror -Ilib/kgate/include -o out/san/test_report tests/host/test_report.c lib/kgate/src/kgreport.c
	out/san/test_report
	$(HOSTCC) -std=c11 $(SAN) -Wall -Wextra -Werror -Ikickgated -o out/san/test_culprit tests/host/test_culprit.c kickgated/culprit_pick.c
	out/san/test_culprit

# Fuzzing. With libFuzzer (clang on Linux): make fuzz FUZZ_SECONDS=60.
# Anywhere else: make fuzz-smoke (seeded random inputs under the sanitizers).
FUZZ_SECONDS ?= 30
fuzz:
	mkdir -p out/fuzz/corpus-ladder out/fuzz/corpus-report out/fuzz/corpus-culprit
	clang -std=c11 -fsanitize=fuzzer,address,undefined -g -O1 -Ikickgated -o out/fuzz/fuzz_ladder tests/fuzz/fuzz_ladder.c kickgated/ladder.c
	clang -std=c11 -D_POSIX_C_SOURCE=200809L -fsanitize=fuzzer,address,undefined -g -O1 -Ilib/kgate/include -o out/fuzz/fuzz_report tests/fuzz/fuzz_report.c lib/kgate/src/kgreport.c
	out/fuzz/fuzz_ladder -max_total_time=$(FUZZ_SECONDS) out/fuzz/corpus-ladder
	out/fuzz/fuzz_report -max_total_time=$(FUZZ_SECONDS) out/fuzz/corpus-report
	clang -std=c11 -fsanitize=fuzzer,address,undefined -g -O1 -Ikickgated -o out/fuzz/fuzz_culprit tests/fuzz/fuzz_culprit.c kickgated/culprit_pick.c
	out/fuzz/fuzz_culprit -max_total_time=$(FUZZ_SECONDS) out/fuzz/corpus-culprit
fuzz-smoke:
	mkdir -p out/fuzz
	$(HOSTCC) -std=c11 $(SAN) -Ikickgated -o out/fuzz/smoke_ladder tests/fuzz/fuzz_ladder.c tests/fuzz/standalone.c kickgated/ladder.c
	$(HOSTCC) -std=c11 -D_POSIX_C_SOURCE=200809L $(SAN) -Ilib/kgate/include -o out/fuzz/smoke_report tests/fuzz/fuzz_report.c tests/fuzz/standalone.c lib/kgate/src/kgreport.c
	out/fuzz/smoke_ladder -n 300000
	out/fuzz/smoke_report -n 300000
	$(HOSTCC) -std=c11 $(SAN) -Ikickgated -o out/fuzz/smoke_culprit tests/fuzz/fuzz_culprit.c tests/fuzz/standalone.c kickgated/culprit_pick.c
	out/fuzz/smoke_culprit -n 300000

# Static analysis: clang's analyzer on the OS-independent code (host), and GCC's
# -fanalyzer on everything that runs on QNX (inside the SDP environment: qcc is gcc 12).
analyze-host:
	$(HOSTCC) --analyze -Xanalyzer -analyzer-output=text -std=c11 -Ikickgated kickgated/ladder.c kickgated/culprit_pick.c
	$(HOSTCC) --analyze -Xanalyzer -analyzer-output=text -std=c11 -D_POSIX_C_SOURCE=200809L -Ilib/kgate/include lib/kgate/src/kgreport.c
analyze:
	for f in kickgated/kickgated.c kickgated/ladder.c kickgated/record.c kickgated/culprit.c kickgated/culprit_pick.c drivers/qwdtd/qwdtd.c \
	         services/kgwebd/kgwebd.c services/station/station-svc.c tools/kgctl/kgctl.c $(QWDT_SRC) $(KGATE_SRC); do \
	  $(CC) $(CFLAGS) -fanalyzer -c $$f -o /dev/null || exit 1; done

clean:
	rm -rf out

.PHONY: all clean test-host test-sanitize fuzz fuzz-smoke analyze analyze-host

# qdrv-oracle exercise binaries: the reference backend and each frozen mutant
ORACLE_OUT := out/oracle
oracle-variants:
	mkdir -p $(ORACLE_OUT)/src
	python3 oracle/mutants/mutants.py write $(ORACLE_OUT)/src
	for f in $(ORACLE_OUT)/src/*.c; do v=$$(basename $$f .c); \
	  $(CC) $(CFLAGS) -Wno-unused-function -Wno-unused-variable -o $(ORACLE_OUT)/wdt-exercise-$$v oracle/exercise/wdt-exercise.c $$f lib/qwdt/src/backend_soft.c -lpci || exit 1; done

.PHONY: oracle-variants
