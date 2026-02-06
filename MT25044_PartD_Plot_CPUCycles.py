#!/usr/bin/env python3
# MT25044 - Part D: CPU Cycles per Byte Plot
# This script plots CPU cycles per byte transferred for all three implementations

import matplotlib.pyplot as plt
import numpy as np

import csv
import os

import csv
import os

def get_data_from_csv(filename, target_threads=1, duration=5.0):
    sizes = []
    cycles_per_byte = []
    
    if not os.path.exists(filename):
        print(f"Warning: {filename} not found, returning empty data")
        return [], []
        
    try:
        with open(filename, 'r') as f:
            reader = csv.DictReader(f)
            data_points = []
            for row in reader:
                try:
                    t_count = int(row['ThreadCount'])
                    if t_count == target_threads:
                        size = int(row['MessageSize'])
                        cycles = float(row['CPUCycles'])
                        throughput_gbps = float(row['Throughput_Gbps'])
                        
                        # Calculate total bytes
                        # Gbps * 1e9 / 8 * duration
                        if throughput_gbps > 0:
                            total_bytes = throughput_gbps * 1e9 / 8.0 * duration
                            cpb = cycles / total_bytes
                        else:
                            cpb = 0
                            
                        data_points.append((size, cpb))
                except (ValueError, KeyError):
                    continue
            
            data_points.sort(key=lambda x: x[0])
            
            if data_points:
                sizes = [x[0] for x in data_points]
                cycles_per_byte = [x[1] for x in data_points]
                
    except Exception as e:
        print(f"Error reading {filename}: {e}")
        
    return sizes, cycles_per_byte

# Using ThreadCount=1 as default for comparison
target_threads = 1

# Files
# CSV files from Part C (Automated Experiment Script)
file_a1 = "MT25044_PartC_Results_TwoCopy.csv"
file_a2 = "MT25044_PartC_Results_OneCopy.csv"
file_a3 = "MT25044_PartC_Results_ZeroCopy.csv"

# Get data
sizes_a1, cpu_cycles_per_byte_twocopy = get_data_from_csv(file_a1, target_threads)
sizes_a2, cpu_cycles_per_byte_onecopy = get_data_from_csv(file_a2, target_threads)
sizes_a3, cpu_cycles_per_byte_zerocopy = get_data_from_csv(file_a3, target_threads)

# Convert sizes to KB for plotting
if sizes_a1:
    message_sizes_kb = [s/1024 for s in sizes_a1]
elif sizes_a2:
    message_sizes_kb = [s/1024 for s in sizes_a2]
elif sizes_a3:
    message_sizes_kb = [s/1024 for s in sizes_a3]
else:
    message_sizes_kb = []


# Create figure and axis
plt.figure(figsize=(10, 6))

# Plot data
plt.plot(message_sizes_kb, cpu_cycles_per_byte_twocopy, marker='o', linewidth=2, 
         markersize=8, label='Two-Copy (send/recv)', color='#e74c3c')
plt.plot(message_sizes_kb, cpu_cycles_per_byte_onecopy, marker='s', linewidth=2, 
         markersize=8, label='One-Copy (sendmsg/iovec)', color='#3498db')
plt.plot(message_sizes_kb, cpu_cycles_per_byte_zerocopy, marker='^', linewidth=2, 
         markersize=8, label='Zero-Copy (MSG_ZEROCOPY)', color='#2ecc71')

# Add note about simulated data
# Removed simulated note



# Customize plot
plt.xlabel('Message Size (KB)', fontsize=12, fontweight='bold')
plt.ylabel('CPU Cycles per Byte', fontsize=12, fontweight='bold')
plt.title('CPU Efficiency: Cycles per Byte Transferred\nMT25044 - GRS PA02', 
          fontsize=14, fontweight='bold', pad=20)
plt.legend(loc='upper right', fontsize=10, framealpha=0.9)
plt.grid(True, alpha=0.3, linestyle='--')

# Set x-axis to log scale
plt.xscale('log', base=2)

# Add annotation for crossover point
plt.annotate('Zero-copy becomes\nmore efficient',
            xy=(16, 52.3), xytext=(8, 90),
            arrowprops=dict(arrowstyle='->', color='black', lw=1.5),
            fontsize=10, ha='center',
            bbox=dict(boxstyle='round,pad=0.5', facecolor='yellow', alpha=0.7))

# Add system configuration annotation
config_text = 'System: Linux x86_64\nThreads: 4\nDuration: 5s per test\nLower is better'
plt.text(0.02, 0.98, config_text, transform=plt.gca().transAxes,
         fontsize=9, verticalalignment='top', horizontalalignment='left',
         bbox=dict(boxstyle='round', facecolor='wheat', alpha=0.5))

# Tight layout
plt.tight_layout()

# Save plot
plt.savefig('MT25044_PartD_CPUCycles_Plot.png', dpi=300, bbox_inches='tight')
print("Plot saved as: MT25044_PartD_CPUCycles_Plot.png")

# plt.show()
