# MT25044 - Network I/O Performance Analysis

## Overview

This project implements and analyzes three different Inter-Process Communication (IPC) mechanisms to compare their performance characteristics:

- **A1 (Two-Copy)**: Traditional `send()`/`recv()` with manual serialization
- **A2 (One-Copy)**: `sendmsg()`/`recvmsg()` with scatter-gather I/O (iovec)
- **A3 (Zero-Copy)**: `sendmsg()` with `MSG_ZEROCOPY` flag for DMA transfers

The project measures throughput, latency, CPU cycles, cache misses, and context switches across different message sizes and thread counts.

---

## Project Structure

### Part A: Implementations

**Source Files:**
- `MT25044_PartA_A1_Server.c` / `MT25044_PartA_A1_Client.c` - Two-Copy implementation
- `MT25044_PartA_A2_Server.c` / `MT25044_PartA_A2_Client.c` - One-Copy implementation
- `MT25044_PartA_A3_Server.c` / `MT25044_PartA_A3_Client.c` - Zero-Copy implementation
- `MT25044_PartA_Common.h` - Shared definitions and utilities

### Part B: Profiling and Measurement (Generated after running MT25044_PartC_Experiment.sh)

**Output Files (TXT - Formatted Measurements):**

These files are **automatically generated** when you run `MT25044_PartC_Experiment.sh`:

- `MT25044_PartB_TwoCopy_Measurements.txt` - Contains 16 formatted tables (one per experiment)
- `MT25044_PartB_OneCopy_Measurements.txt` - Contains 16 formatted tables (one per experiment)
- `MT25044_PartB_ZeroCopy_Measurements.txt` - Contains 16 formatted tables (one per experiment)

Each table includes all required metrics:
- Throughput (Gbps)
- Latency (µs)
- CPU Cycles
- L1 Cache Misses
- LLC Cache Misses
- Context Switches

### Part C: Automated Experiment Script

**Script:**
- `MT25044_PartC_Experiment.sh` - Automated experiment runner

**Output Files (CSV - Raw Data):**
- `MT25044_PartC_Results_TwoCopy.csv`
- `MT25044_PartC_Results_OneCopy.csv`
- `MT25044_PartC_Results_ZeroCopy.csv`

### Part D: Plotting and Visualization

**Python Scripts:**
- `MT25044_PartD_Plot_Throughput.py` - Throughput vs Message Size (4 subplots for thread counts 1, 2, 4, 8)
- `MT25044_PartD_Plot_Latency.py` - Latency vs Message Size (4 subplots for thread counts 1, 2, 4, 8)
- `MT25044_PartD_Plot_CPUCycles.py` - CPU Cycles vs Message Size (4 subplots for thread counts 1, 2, 4, 8)
- `MT25044_PartD_Plot_CacheMisses.py` - L1 & LLC Cache Misses vs Message Size (4 rows × 2 columns for thread counts 1, 2, 4, 8)

**Output Files (PNG - Plots):**
- `MT25044_PartD_Throughput_Plot.png`
- `MT25044_PartD_Latency_Plot.png`
- `MT25044_PartD_CPUCycles_Plot.png`
- `MT25044_PartD_CacheMisses_Plot.png`

### Part E: Analysis and Reasoning

**Analysis Document:**
- `MT25044_PartE_Analysis.pdf` - Detailed performance analysis (converted from TXT)

### Supporting Files

**Build System:**
- `Makefile` - Build configuration

---

## Requirements

### System Requirements
- **OS**: Linux (Ubuntu 20.04+ recommended)
- **Kernel**: 4.14+ (for MSG_ZEROCOPY support)
- **Privileges**: sudo access (for network namespaces and perf)

### Software Dependencies
- **Compiler**: GCC with C11 support
- **Libraries**: pthread
- **Tools**: 
  - `perf` (install: `sudo apt install linux-tools-generic`)
  - `python3` with `matplotlib` (install: `sudo apt install python3-matplotlib`)
- **Network**: `iproute2` package (for network namespaces)

---

## Building the Project

### Compile All Implementations

```bash
make clean
make all
```

This will create 6 executables:
- `MT25044_PartA_A1_Server` / `MT25044_PartA_A1_Client`
- `MT25044_PartA_A2_Server` / `MT25044_PartA_A2_Client`
- `MT25044_PartA_A3_Server` / `MT25044_PartA_A3_Client`

---

## Running Experiments

### Option 1: Automated Experiments (Recommended)

Run all experiments automatically with different message sizes and thread counts:

```bash
sudo bash MT25044_PartC_Experiment.sh
```

**What it does:**
1. Compiles all implementations
2. Runs experiments with:
   - Message sizes: 1KB, 4KB, 16KB, 64KB
   - Thread counts: 1, 2, 4, 8
3. Collects metrics using `perf stat`:
   - Throughput (Gbps)
   - Latency (µs)
   - CPU Cycles
   - L1 Cache Misses
   - LLC Cache Misses
   - Context Switches
4. Generates CSV files and formatted TXT files
5. Generates plots (if matplotlib is installed)

**Duration:** Approximately 5-10 minutes

---

### Option 2: Manual Testing with Network Namespaces

For testing individual implementations or custom configurations.

#### Step 1: Setup Network Namespaces Manually

Run these commands to create the network namespaces:

```bash
# Remove any existing namespaces
sudo ip netns del server_ns 2>/dev/null || true
sudo ip netns del client_ns 2>/dev/null || true

# Create namespaces
sudo ip netns add server_ns
sudo ip netns add client_ns

# Create veth pair
sudo ip link add veth_srv type veth peer name veth_cli

# Assign to namespaces
sudo ip link set veth_srv netns server_ns
sudo ip link set veth_cli netns client_ns

# Configure IPs
sudo ip netns exec server_ns ip addr add 10.200.1.1/24 dev veth_srv
sudo ip netns exec client_ns ip addr add 10.200.1.2/24 dev veth_cli

# Bring up interfaces
sudo ip netns exec server_ns ip link set veth_srv up
sudo ip netns exec client_ns ip link set veth_cli up
sudo ip netns exec server_ns ip link set lo up
sudo ip netns exec client_ns ip link set lo up

echo "✓ Network namespaces configured!"
```

**What this creates:**
- **Server namespace**: `server_ns` (IP: 10.200.1.1)
- **Client namespace**: `client_ns` (IP: 10.200.1.2)
- **Virtual ethernet pair**: `veth_srv` ↔ `veth_cli`

#### Step 2: Run Server and Client

**A1 (Two-Copy) Example:**

```bash
# Terminal 1: Start server in server namespace
sudo ip netns exec server_ns ./MT25044_PartA_A1_Server 9000 4096 10 4

# Terminal 2: Run client in client namespace
sudo ip netns exec client_ns ./MT25044_PartA_A1_Client 10.200.1.1 9000 1024 10 2
```

**A2 (One-Copy) Example:**

```bash
# Terminal 1: Start server
sudo ip netns exec server_ns ./MT25044_PartA_A2_Server 9000 4096 10 4

# Terminal 2: Run client
sudo ip netns exec client_ns ./MT25044_PartA_A2_Client 10.200.1.1 9000 1024 10 2
```

**A3 (Zero-Copy) Example:**

```bash
# Terminal 1: Start server
sudo ip netns exec server_ns ./MT25044_PartA_A3_Server 9000 4096 10 4

# Terminal 2: Run client
sudo ip netns exec client_ns ./MT25044_PartA_A3_Client 10.200.1.1 9000 1024 10 2
```

#### Step 3: Cleanup Network Namespaces

After testing, remove the namespaces:

```bash
sudo ip netns del server_ns 2>/dev/null || true
sudo ip netns del client_ns 2>/dev/null || true
echo "✓ Network namespaces removed!"
```

---

## Command-Line Arguments

### Server

```bash
./MT25044_PartA_A[1|2|3]_Server <port> <message_size> <duration> [max_clients]
```

**Parameters:**
- `port`: Port number to listen on (e.g., 9000)
- `message_size`: Size of messages server sends (bytes)
- `duration`: How long to run (seconds)
- `max_clients`: Maximum concurrent clients (default: 10)

**Example:**
```bash
./MT25044_PartA_A1_Server 9000 4096 10 4
```
Server listens on port 9000, sends 4KB messages, runs for 10 seconds, accepts up to 4 clients.

### Client

```bash
./MT25044_PartA_A[1|2|3]_Client <server_ip> <port> <message_size> <duration> [num_threads]
```

**Parameters:**
- `server_ip`: Server IP address (use 10.200.1.1 for namespaces)
- `port`: Server port number
- `message_size`: Size of messages client sends (bytes)
- `duration`: How long to run (seconds)
- `num_threads`: Number of concurrent client threads (default: 1)

**Example:**
```bash
./MT25044_PartA_A1_Client 10.200.1.1 9000 1024 10 2
```
Client connects to 10.200.1.1:9000, sends 1KB messages, runs for 10 seconds with 2 threads.

---

## Understanding Network Namespaces

### Why Network Namespaces?

Network namespaces provide **process isolation** for accurate performance measurement:
- Prevents interference from other network traffic
- Provides dedicated network stack per namespace
- Enables controlled testing environment

### Namespace Configuration

```
┌─────────────────────────────────────────────────────────┐
│  HOST SYSTEM                                            │
│                                                         │
│  ┌──────────────────────┐   ┌──────────────────────┐   │
│  │  server_ns           │   │  client_ns           │   │
│  │  IP: 10.200.1.1      │   │  IP: 10.200.1.2      │   │
│  │                      │   │                      │   │
│  │  [Server Process]    │   │  [Client Process]    │   │
│  │         │            │   │         │            │   │
│  │         ↓            │   │         ↓            │   │
│  │      veth0 ←─────────┼───┼──────→ veth1         │   │
│  └──────────────────────┘   └──────────────────────┘   │
│                                                         │
└─────────────────────────────────────────────────────────┘
```

### Useful Namespace Commands

**List all namespaces:**
```bash
sudo ip netns list
```

**Execute command in namespace:**
```bash
sudo ip netns exec server_ns <command>
```

**Check network interfaces in namespace:**
```bash
sudo ip netns exec server_ns ip addr
```

**Test connectivity:**
```bash
sudo ip netns exec client_ns ping 10.200.1.1
```

---

## Viewing Results

### CSV Files (Part C)

Raw data in CSV format for analysis:

```bash
cat MT25044_PartC_Results_TwoCopy.csv
```

**Columns:**
- Implementation
- MessageSize
- ThreadCount
- Throughput_Gbps
- Latency_us
- CPUCycles
- L1CacheMisses
- LLCCacheMisses
- ContextSwitches

### TXT Files (Part B)

Human-readable formatted measurements:

```bash
cat MT25044_PartB_TwoCopy_Measurements.txt
```

### Plots (Part D)

View generated plots:

```bash
xdg-open MT25044_PartD_Throughput_Plot.png
xdg-open MT25044_PartD_Latency_Plot.png
xdg-open MT25044_PartD_CPUCycles_Plot.png
xdg-open MT25044_PartD_CacheMisses_Plot.png
```

### Analysis (Part E)

Read the detailed performance analysis:

```bash
xdg-open MT25044_PartE_Analysis.pdf
```

Or on systems without xdg-open:
```bash
evince MT25044_PartE_Analysis.pdf    # GNOME
okular MT25044_PartE_Analysis.pdf    # KDE
```

---

## Troubleshooting

### Issue: "perf_event_paranoid" Error

**Solution:**
```bash
sudo sysctl -w kernel.perf_event_paranoid=1
```

### Issue: "MSG_ZEROCOPY not supported"

**Cause:** Kernel version < 4.14 or feature not enabled

**Solution:** A3 client will automatically fallback to regular sendmsg()

### Issue: "Network namespace already exists"

**Solution:**
```bash
sudo bash MT25044_Namespace_cleanup.sh
sudo bash MT25044_Namespace_setup.sh
```

### Issue: "Permission denied" when running experiments

**Solution:** Use `sudo` for all commands that involve namespaces or perf

### Issue: Plots not generated

**Solution:** Install matplotlib:
```bash
sudo apt install python3-matplotlib
```

Then run plotting scripts manually:
```bash
python3 MT25044_PartD_Plot_Throughput.py
python3 MT25044_PartD_Plot_Latency.py
python3 MT25044_PartD_Plot_CPUCycles.py
python3 MT25044_PartD_Plot_CacheMisses.py
```

---

## Performance Comparison Summary

| Implementation | Message Size | Throughput | CPU Cycles | Cache Misses | Best For |
|----------------|--------------|------------|------------|--------------|----------|
| **A1 (Two-Copy)** | Small (<16KB) | Good | High | High | Simple applications, small messages |
| **A2 (One-Copy)** | Medium-Large | Better | Medium | Medium | Structured data, moderate sizes |
| **A3 (Zero-Copy)** | Large (>16KB) | Best | Low | Low | High-throughput, large transfers |

---

## Key Findings

1. **Zero-copy** has high fixed overhead; only efficient for large messages (>16KB)
2. **LLC (L3 cache)** shows 37% miss reduction in One-Copy vs Two-Copy
3. **Thread count** causes super-linear cache contention growth in Two-Copy
4. **One-copy** outperforms Two-Copy at 64KB+ (41-145% improvement)
5. **Zero-copy** outperforms Two-Copy at 64KB+ (62-144% improvement)
6. **4-thread Two-Copy** shows performance collapse due to cache thrashing

See `MT25044_PartE_Analysis.txt` for detailed analysis.

---

## License

This project is for educational purposes as part of MT25044 coursework.

---

## Author

MT25044 - Network I/O Performance Analysis Project
