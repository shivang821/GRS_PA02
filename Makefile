# MT25044
# Makefile for GRS PA02 - Network I/O Analysis
# Compiles all three socket implementations (two-copy, one-copy, zero-copy)

CC = gcc
CFLAGS = -std=c11 -Wall -pthread -O2
LDFLAGS = -pthread -lrt

# Target executables
TARGETS = MT25044_PartA_A1_Server MT25044_PartA_A1_Client \
          MT25044_PartA_A2_Server MT25044_PartA_A2_Client \
          MT25044_PartA_A3_Server MT25044_PartA_A3_Client

# Default target
all: $(TARGETS)

# Part A1: Two-Copy Implementation
MT25044_PartA_A1_Server: MT25044_PartA_A1_Server.c MT25044_PartA_Common.h
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

MT25044_PartA_A1_Client: MT25044_PartA_A1_Client.c MT25044_PartA_Common.h
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# Part A2: One-Copy Implementation
MT25044_PartA_A2_Server: MT25044_PartA_A2_Server.c MT25044_PartA_Common.h
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

MT25044_PartA_A2_Client: MT25044_PartA_A2_Client.c MT25044_PartA_Common.h
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# Part A3: Zero-Copy Implementation
MT25044_PartA_A3_Server: MT25044_PartA_A3_Server.c MT25044_PartA_Common.h
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

MT25044_PartA_A3_Client: MT25044_PartA_A3_Client.c MT25044_PartA_Common.h
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# Clean target - removes all generated files
clean:
	@echo "Cleaning all generated files..."
	rm -f $(TARGETS)
	rm -f *.o
	rm -f MT25044_PartC_Results_*.csv
	rm -f perf.data perf.data.old
	rm -f MT25044_PartD_*_Plot.png
	rm -f *.txt
	rm -f *.log
	rm -f *.dat
	rm -f *~
	rm -f *.backup
	@echo "Clean complete!"

# Deep clean - also removes backup C files
distclean: clean
	@echo "Deep cleaning (including backups)..."
	rm -f *.c.backup
	rm -f *.h.backup
	@echo "Deep clean complete!"

# Help target
help:
	@echo "Available targets:"
	@echo "  all       - Build all implementations (default)"
	@echo "  clean     - Remove all generated files (binaries, plots, CSVs, etc.)"
	@echo "  distclean - Deep clean (also removes backup files)"
	@echo "  help      - Show this help message"
	@echo ""
	@echo "Implementations:"
	@echo "  A1: Two-Copy (send/recv)"
	@echo "  A2: One-Copy (sendmsg with iovec)"
	@echo "  A3: Zero-Copy (sendmsg with MSG_ZEROCOPY)"
	@echo ""
	@echo "Files cleaned by 'make clean':"
	@echo "  - Compiled binaries (MT25044_PartA_A*_Server/Client)"
	@echo "  - Object files (*.o)"
	@echo "  - CSV results (MT25044_PartC_Results_*.csv)"
	@echo "  - Perf data (perf.data*)"
	@echo "  - Plot images (MT25044_PartD_*_Plot.png)"
	@echo "  - PDF files (*.pdf)"
	@echo "  - Log files (*.log)"
	@echo "  - Data files (*.dat)"
	@echo "  - Backup files (*~, *.backup)"

.PHONY: all clean distclean help
