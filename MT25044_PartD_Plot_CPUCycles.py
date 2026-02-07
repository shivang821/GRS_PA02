#!/usr/bin/env python3
# MT25044 - Part D: CPU Cycles vs Message Size Plot (All Thread Counts)
# This script plots CPU cycles against message size for all three implementations
# with 4 subplots for thread counts 1, 2, 4, and 8

import matplotlib
matplotlib.use('Agg')  # Use non-interactive backend
import matplotlib.pyplot as plt
import numpy as np
import csv
import os

def get_data_from_csv(filename, target_threads):
    sizes = []
    cpu_cycles = []
    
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
                        data_points.append((size, cycles))
                except (ValueError, KeyError):
                    continue
            
            # Sort by message size
            data_points.sort(key=lambda x: x[0])
            
            # Unzip into lists
            if data_points:
                sizes = [x[0] for x in data_points]
                cpu_cycles = [x[1] for x in data_points]
                
    except Exception as e:
        print(f"Error reading {filename}: {e}")
        
    return sizes, cpu_cycles

# CSV files from Part C
file_a1 = "MT25044_PartC_Results_TwoCopy.csv"
file_a2 = "MT25044_PartC_Results_OneCopy.csv"
file_a3 = "MT25044_PartC_Results_ZeroCopy.csv"

# Thread counts to plot
thread_counts = [1, 2, 4, 8]

# Create figure with 2x2 subplots
fig, axes = plt.subplots(2, 2, figsize=(14, 10))
fig.suptitle('Network I/O CPU Cycles vs Message Size (All Thread Counts)\nMT25044 - GRS PA02', 
             fontsize=16, fontweight='bold', y=0.995)

# Flatten axes for easier iteration
axes = axes.flatten()

for idx, thread_count in enumerate(thread_counts):
    ax = axes[idx]
    
    # Get data for this thread count
    sizes_a1, cycles_twocopy = get_data_from_csv(file_a1, thread_count)
    sizes_a2, cycles_onecopy = get_data_from_csv(file_a2, thread_count)
    sizes_a3, cycles_zerocopy = get_data_from_csv(file_a3, thread_count)
    
    # Convert sizes to KB and cycles to billions
    if sizes_a1:
        message_sizes_kb = [s/1024 for s in sizes_a1]
        cycles_twocopy_b = [c/1e9 for c in cycles_twocopy]
    else:
        message_sizes_kb = []
        cycles_twocopy_b = []
        
    if sizes_a2:
        cycles_onecopy_b = [c/1e9 for c in cycles_onecopy]
    else:
        cycles_onecopy_b = []
        
    if sizes_a3:
        if not message_sizes_kb:
            message_sizes_kb = [s/1024 for s in sizes_a3]
        cycles_zerocopy_b = [c/1e9 for c in cycles_zerocopy]
    else:
        cycles_zerocopy_b = []
    
    # Plot data
    if message_sizes_kb and cycles_twocopy_b:
        ax.plot(message_sizes_kb, cycles_twocopy_b, marker='o', linewidth=2, 
                markersize=6, label='Two-Copy (send/recv)', color='#e74c3c')
    if message_sizes_kb and cycles_onecopy_b:
        ax.plot(message_sizes_kb, cycles_onecopy_b, marker='s', linewidth=2, 
                markersize=6, label='One-Copy (sendmsg/iovec)', color='#3498db')
    if message_sizes_kb and cycles_zerocopy_b:
        ax.plot(message_sizes_kb, cycles_zerocopy_b, marker='^', linewidth=2, 
                markersize=6, label='Zero-Copy (MSG_ZEROCOPY)', color='#2ecc71')
    
    # Customize subplot
    ax.set_xlabel('Message Size (KB)', fontsize=10, fontweight='bold')
    ax.set_ylabel('CPU Cycles (Billions)', fontsize=10, fontweight='bold')
    ax.set_title(f'Thread Count: {thread_count}', fontsize=12, fontweight='bold', pad=10)
    ax.legend(loc='upper left', fontsize=8, framealpha=0.9)
    ax.grid(True, alpha=0.3, linestyle='--')
    ax.set_xscale('log', base=2)

# Tight layout
plt.tight_layout()

# Save plot
output_file = 'MT25044_PartD_CPUCycles_Plot.png'
plt.savefig(output_file, dpi=300, bbox_inches='tight')
print(f"Plot saved as: {output_file}")

# plt.show()
