#!/bin/bash
# MT25044 - Part C: Automated Experiment Script
# This script compiles all implementations, runs experiments across different
# message sizes and thread counts, and collects profiling data using perf
#
# IMPORTANT: Uses Linux network namespaces for process isolation (course requirement)
# Requires sudo to create network namespaces and virtual ethernet pairs
# Run with: sudo bash MT25044_PartC_Experiment.sh

set -e  # Exit on error

# Configuration
MESSAGE_SIZES=(1024 4096 16384 65536)  # 1KB, 4KB, 16KB, 64KB
THREAD_COUNTS=(1 2 4 8)
DURATION=5  # seconds per experiment
PORT_BASE=9000

# Server and client IPs (for loopback testing)
SERVER_IP="127.0.0.1"

# Color output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

echo -e "${GREEN}========================================${NC}"
echo -e "${GREEN}MT25044 - Network I/O Analysis${NC}"
echo -e "${GREEN}Automated Experiment Script${NC}"
echo -e "${GREEN}========================================${NC}"
echo ""

# Check if running as root (required for network namespaces)
if [ "$EUID" -ne 0 ]; then 
    echo -e "${RED}This script requires sudo to create network namespaces${NC}"
    echo "Please run: sudo bash MT25044_PartC_Experiment.sh"
    exit 1
fi

echo -e "${YELLOW}Running with network namespaces for process isolation${NC}"
echo ""

# Step 1: Compile all implementations
echo -e "${YELLOW}[Step 1/4] Compiling all implementations...${NC}"
make clean
make all

if [ $? -ne 0 ]; then
    echo -e "${RED}Compilation failed!${NC}"
    exit 1
fi

echo -e "${GREEN}✓ Compilation successful${NC}"
echo ""

# Step 2: Check perf availability
echo -e "${YELLOW}[Step 2/4] Checking perf availability...${NC}"
if ! command -v perf &> /dev/null; then
    echo -e "${RED}perf tool not found. Please install linux-tools package.${NC}"
    echo "On Ubuntu/Debian: sudo apt-get install linux-tools-generic"
    exit 1
fi

# Check perf permissions
PERF_PARANOID=$(cat /proc/sys/kernel/perf_event_paranoid 2>/dev/null || echo "4")
if [ "$PERF_PARANOID" -gt 2 ]; then
    echo -e "${YELLOW}Warning: perf_event_paranoid is set to $PERF_PARANOID${NC}"
    echo "For full perf functionality, run:"
    echo "  sudo sysctl -w kernel.perf_event_paranoid=1"
    echo "Continuing anyway..."
fi

echo -e "${GREEN}✓ perf is available${NC}"
echo ""

# Step 3: Initialize CSV files (Part C: Automated Experiment Script)
echo -e "${YELLOW}[Step 3/4] Initializing CSV files...${NC}"

CSV_A1="MT25044_PartC_Results_TwoCopy.csv"
CSV_A2="MT25044_PartC_Results_OneCopy.csv"
CSV_A3="MT25044_PartC_Results_ZeroCopy.csv"

# CSV headers
HEADER="Implementation,MessageSize,ThreadCount,Throughput_Gbps,Latency_us,CPUCycles,L1CacheMisses,LLCCacheMisses,ContextSwitches"

echo "$HEADER" > "$CSV_A1"
echo "$HEADER" > "$CSV_A2"
echo "$HEADER" > "$CSV_A3"

echo -e "${GREEN}✓ CSV files initialized${NC}"
echo ""

# Network namespace configuration
SERVER_NS="server_ns"
CLIENT_NS="client_ns"
SERVER_IP="10.200.1.1"
CLIENT_IP="10.200.1.2"

# Function to setup network namespaces
setup_namespaces() {
    # Cleanup any existing namespaces first
    ip netns del server_ns 2>/dev/null || true
    ip netns del client_ns 2>/dev/null || true
    
    # Create namespaces
    ip netns add server_ns
    ip netns add client_ns
    
    # Create veth pair
    ip link add veth_srv type veth peer name veth_cli
    
    # Assign to namespaces
    ip link set veth_srv netns server_ns
    ip link set veth_cli netns client_ns
    
    # Configure IPs
    ip netns exec server_ns ip addr add 10.200.1.1/24 dev veth_srv
    ip netns exec client_ns ip addr add 10.200.1.2/24 dev veth_cli
    
    # Bring up interfaces
    ip netns exec server_ns ip link set veth_srv up
    ip netns exec client_ns ip link set veth_cli up
    ip netns exec server_ns ip link set lo up
    ip netns exec client_ns ip link set lo up
}

# Function to cleanup namespaces
cleanup_namespaces() {
    ip netns del server_ns 2>/dev/null || true
    ip netns del client_ns 2>/dev/null || true
}

# Function to run experiment
run_experiment() {
    local impl=$1
    local impl_name=$2
    local msg_size=$3
    local threads=$4
    local csv_file=$5
    local port=$6
    local output_txt=$7
    
    local server_bin="./MT25044_PartA_${impl}_Server"
    local client_bin="./MT25044_PartA_${impl}_Client"
    
    echo -e "${YELLOW}Running: ${impl_name}, MsgSize=${msg_size}B, Threads=${threads}${NC}"
    
    local perf_output="perf_${impl}_${msg_size}_${threads}.txt"
    
    # Setup network namespaces for this experiment
    setup_namespaces
    
    # Run server in server namespace with perf stat
    # Using generic 'cache-misses' (LLC) and 'L1-dcache-load-misses'
    ip netns exec $SERVER_NS perf stat -e cycles,instructions,cache-misses,L1-dcache-load-misses,context-switches \
        -o "$perf_output" \
        $server_bin $port $msg_size $DURATION &
    
    local server_pid=$!
    
    # Wait for server to start
    sleep 1
    
    # Run client in client namespace and capture output
    local client_output=$(ip netns exec $CLIENT_NS $client_bin $SERVER_IP $port $msg_size $DURATION $threads 2>&1 || true)
    
    # Optional: Uncomment to see full client output for debugging
    # echo "$client_output"
    
    # Wait for server to finish
    sleep 2
    
    # Stop the server gracefully so perf can finalize stats
    # We kill the SERVER process directly inside the namespace.
    # perf (running as parent) will see child exit, print stats, and finish.
    echo "DEBUG: Signaling server to stop..."
    ip netns exec $SERVER_NS pkill -INT -f "$(basename $server_bin)" || true
    
    # Wait for the background perf/ip wrapper ($server_pid) to finish
    wait $server_pid 2>/dev/null || true
    
    # Wait for perf to write the file
    sleep 1
    
    # Verify perf output exists
    if [ ! -s "$perf_output" ]; then
        echo "WARNING: Perf output file is empty! Perf might have crashed."
    fi
    
    # Cleanup namespaces after experiment
    cleanup_namespaces
    
    # Parse client output for throughput and latency
    local throughput=$(echo "$client_output" | grep "Throughput:" | awk '{print $2}')
    local latency=$(echo "$client_output" | grep "Average latency:" | awk '{print $3}')
    
    # Default values if parsing fails
    throughput=${throughput:-0.0}
    latency=${latency:-0.0}
    
    # Parse perf output
    # Aggressive parsing for Hybrid CPUs:
    # 1. Grep for the keyword (e.g. cycles)
    # 2. Extract ONLY numbers (and newlines)
    # 3. Sort numerically descending to pick the largest count (avoids 0 or <not counted>)
    
    local cpu_cycles=$(grep "cycles" "$perf_output" | tr -cd '0-9\n' | sort -nr | head -n 1)
    local llc_misses=$(grep "cache-misses" "$perf_output" | tr -cd '0-9\n' | sort -nr | head -n 1)
    local l1_misses=$(grep "L1-dcache-load-misses" "$perf_output" | tr -cd '0-9\n' | sort -nr | head -n 1)
    local ctx_switches=$(grep "context-switches" "$perf_output" | tr -cd '0-9\n' | sort -nr | head -n 1)

    # Check for empty values after parsing
    cpu_cycles=${cpu_cycles:-0}
    l1_misses=${l1_misses:-0}
    llc_misses=${llc_misses:-0}
    ctx_switches=${ctx_switches:-0}
    
    # Write to CSV
    echo "$impl_name,$msg_size,$threads,$throughput,$latency,$cpu_cycles,$l1_misses,$llc_misses,$ctx_switches" >> "$csv_file"
    
    echo -e "${GREEN}  ✓ Throughput: ${throughput} Gbps, Latency: ${latency} µs, CPU: ${cpu_cycles}${NC}"
    
    # Generate Formatted Table directly in Bash
    # We use a subshell to capture the block and redirect to file
    (
        echo ""
        echo "╔══════════════════════════════════════════════════╗"
        printf "║ Run Results: %-8s | %5sB | %1s Threads        ║\n" "${impl_name}" "${msg_size}" "${threads}"
        echo "╠══════════════════════════════════════════════════╣"
        printf "║ %-30s │ %15s ║\n" "Metric" "Value"
        echo "╟──────────────────────────────┼───────────────────╢"
        printf "║ %-30s │ %10.4f Gbps ║\n" "Throughput" "${throughput}"
        printf "║ %-30s │ %10.4f µs   ║\n" "Latency" "${latency}"
        echo "╟──────────────────────────────┼───────────────────╢"
        printf "║ %-30s │ %15s ║\n" "CPU Cycles" "$(printf "%'d" $cpu_cycles 2>/dev/null || echo $cpu_cycles)"
        printf "║ %-30s │ %15s ║\n" "L1 Cache Misses" "$(printf "%'d" $l1_misses 2>/dev/null || echo $l1_misses)"
        printf "║ %-30s │ %15s ║\n" "LLC Cache Misses" "$(printf "%'d" $llc_misses 2>/dev/null || echo $llc_misses)"
        printf "║ %-30s │ %15s ║\n" "Context Switches" "$(printf "%'d" $ctx_switches 2>/dev/null || echo $ctx_switches)"
        echo "╚══════════════════════════════════════════════════╝"
        echo ""
    ) >> "$output_txt"

    # Cleanup
    rm -f "$perf_output"
}

# Step 4: Run experiments
echo -e "${YELLOW}[Step 4/4] Running experiments...${NC}"
echo "This will take approximately $((${#MESSAGE_SIZES[@]} * ${#THREAD_COUNTS[@]} * 3 * ($DURATION + 3))) seconds"
echo ""

# Define Output TXT Files (Part B: Profiling and Measurement)
TXT_A1="MT25044_PartB_TwoCopy_Measurements.txt"
TXT_A2="MT25044_PartB_OneCopy_Measurements.txt"
TXT_A3="MT25044_PartB_ZeroCopy_Measurements.txt"

# Clear existing TXT files and Add Headers
echo "=== Part B: Profiling and Measurement - TwoCopy (A1) ===" > "$TXT_A1"
echo "=== Part B: Profiling and Measurement - OneCopy (A2) ===" > "$TXT_A2"
echo "=== Part B: Profiling and Measurement - ZeroCopy (A3) ===" > "$TXT_A3"

# Experiment counters
experiment_count=0
total_experiments=$((${#MESSAGE_SIZES[@]} * ${#THREAD_COUNTS[@]} * 3))

# Run experiments implementation by implementation
# 1. A1 (TwoCopy)
echo "=== Running A1: Two-Copy Experiments ==="
for msg_size in "${MESSAGE_SIZES[@]}"; do
    for threads in "${THREAD_COUNTS[@]}"; do
        experiment_count=$((experiment_count + 1))
        port=$((PORT_BASE + experiment_count))
        echo "[$experiment_count/$total_experiments] A1 (TwoCopy)"
        run_experiment "A1" "TwoCopy" $msg_size $threads "$CSV_A1" $port "$TXT_A1"
        sleep 1
    done
done

# 2. A2 (OneCopy)
echo "=== Running A2: One-Copy Experiments ==="
for msg_size in "${MESSAGE_SIZES[@]}"; do
    for threads in "${THREAD_COUNTS[@]}"; do
        experiment_count=$((experiment_count + 1))
        port=$((PORT_BASE + experiment_count))
        echo "[$experiment_count/$total_experiments] A2 (OneCopy)"
        run_experiment "A2" "OneCopy" $msg_size $threads "$CSV_A2" $port "$TXT_A2"
        sleep 1
    done
done

# 3. A3 (ZeroCopy)
echo "=== Running A3: Zero-Copy Experiments ==="
for msg_size in "${MESSAGE_SIZES[@]}"; do
    for threads in "${THREAD_COUNTS[@]}"; do
        experiment_count=$((experiment_count + 1))
        port=$((PORT_BASE + experiment_count))
        echo "[$experiment_count/$total_experiments] A3 (ZeroCopy)"
        run_experiment "A3" "ZeroCopy" $msg_size $threads "$CSV_A3" $port "$TXT_A3"
        sleep 1
    done
done

echo -e "${GREEN}========================================${NC}"
echo -e "${GREEN}All experiments completed!${NC}"
echo -e "${GREEN}========================================${NC}"
echo ""
echo "Results saved to:"
echo "  - $CSV_A1"
echo "  - $CSV_A2"
echo "  - $CSV_A3"
echo "  - $TXT_A1"
echo "  - $TXT_A2"
echo "  - $TXT_A3"
echo ""

# Step 5: Generate Plots
echo -e "${YELLOW}[Step 5/5] Generating plots...${NC}"

if command -v python3 &>/dev/null; then
    if python3 -c "import matplotlib.pyplot" &>/dev/null; then
        echo "Python3 and Matplotlib found. Running plotting scripts..."
        
        python3 MT25044_PartD_Plot_Throughput.py || echo "Error running Throughput plot"
        python3 MT25044_PartD_Plot_Latency.py || echo "Error running Latency plot"
        python3 MT25044_PartD_Plot_CPUCycles.py || echo "Error running CPUCycles plot"
        python3 MT25044_PartD_Plot_CacheMisses.py || echo "Error running CacheMisses plot"
        
        echo ""
        echo -e "${GREEN}✓ Plots generated successfully${NC}"
    else
        echo -e "${RED}Matplotlib not found! Plots cannot be generated automatically.${NC}"
        echo "To generate plots, please install python3-matplotlib:"
        echo ""
        echo "  sudo apt install python3-matplotlib"
        echo ""
        echo "Then run the plotting scripts manually:"
        echo "  python3 MT25044_PartD_Plot_Throughput.py"
        echo "  python3 MT25044_PartD_Plot_Latency.py"
        echo "  python3 MT25044_PartD_Plot_CPUCycles.py"
        echo "  python3 MT25044_PartD_Plot_CacheMisses.py"
    fi
else
    echo -e "${RED}Python3 not found! Plots cannot be generated.${NC}"
fi

echo ""
echo -e "${GREEN}Experiment complete!${NC}"
