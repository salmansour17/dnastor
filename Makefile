# dnastor build. Binaries go to bin/.
#   make serial   no MPI, no OpenMP (baseline)
#   make omp      OpenMP only
#   make mpi      MPI only
#   make hybrid   MPI + OpenMP (main configuration)
#   make all      all four
#   make test     unit tests + small end-to-end checks
#   make profile  serial build with gprof instrumentation (-pg), for E11
#   make gflog    serial + OpenMP builds with the earlier log/exp field arithmetic (E12 baseline)
#
# Override the compilers if needed: make hybrid MPICC=mpiicc

CC      ?= gcc
MPICC   ?= mpicc
OPT     ?= -O3 -march=native
GIT_HASH := $(shell git rev-parse --short HEAD 2>/dev/null || echo unknown)
CFLAGS  = $(OPT) -std=gnu11 -Wall -Wextra -Wno-unknown-pragmas -D_FILE_OFFSET_BITS=64 -DGIT_HASH=\"$(GIT_HASH)\"
LDLIBS  = -lm

SRC  = src/main.c src/rs.c src/codec.c src/channel.c src/dataset.c
HDR  = $(wildcard src/*.h)

.PHONY: all serial omp mpi hybrid test profile gflog clean flags

all: serial omp mpi hybrid bin/gen_field

serial: bin/dnastor_serial bin/gen_field
omp:    bin/dnastor_omp bin/gen_field
mpi:    bin/dnastor_mpi bin/gen_field
hybrid: bin/dnastor_hybrid bin/gen_field

bin:
	mkdir -p bin

bin/dnastor_serial: $(SRC) $(HDR) | bin
	$(CC) $(CFLAGS) -o $@ $(SRC) $(LDLIBS)

bin/dnastor_omp: $(SRC) $(HDR) | bin
	$(CC) $(CFLAGS) -fopenmp -o $@ $(SRC) $(LDLIBS)

bin/dnastor_mpi: $(SRC) $(HDR) | bin
	$(MPICC) $(CFLAGS) -DUSE_MPI -o $@ $(SRC) $(LDLIBS)

bin/dnastor_hybrid: $(SRC) $(HDR) | bin
	$(MPICC) $(CFLAGS) -DUSE_MPI -fopenmp -o $@ $(SRC) $(LDLIBS)

profile: bin/dnastor_prof

gflog: bin/dnastor_serial_gflog bin/dnastor_omp_gflog

bin/dnastor_serial_gflog: $(SRC) $(HDR) | bin
	$(CC) $(CFLAGS) -DGF_LOGEXP -o $@ $(SRC) $(LDLIBS)

bin/dnastor_omp_gflog: $(SRC) $(HDR) | bin
	$(CC) $(CFLAGS) -DGF_LOGEXP -fopenmp -o $@ $(SRC) $(LDLIBS)

# -O2 rather than -O3 so the hot functions stay visible to gprof
bin/dnastor_prof: $(SRC) $(HDR) | bin
	$(CC) -O2 -pg -fno-omit-frame-pointer -std=gnu11 -Wall -Wextra -Wno-unknown-pragmas -D_FILE_OFFSET_BITS=64 -DGIT_HASH=\"$(GIT_HASH)\" -o $@ $(SRC) $(LDLIBS)

bin/gen_field: src/gen_field.c src/dataset.c src/dataset.h | bin
	$(CC) $(CFLAGS) -o $@ src/gen_field.c src/dataset.c $(LDLIBS)

bin/test_rs: tests/test_rs.c src/rs.c src/codec.c src/channel.c $(HDR) | bin
	$(CC) $(CFLAGS) -o $@ tests/test_rs.c src/rs.c src/codec.c src/channel.c $(LDLIBS)

test: bin/test_rs bin/dnastor_serial bin/dnastor_serial_gflog
	./bin/test_rs
	sh tests/run_e2e.sh

flags:
	@echo "CC=$(CC) MPICC=$(MPICC)"
	@echo "CFLAGS=$(CFLAGS)"

clean:
	rm -rf bin
