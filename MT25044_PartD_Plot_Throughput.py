#!/usr/bin/env python3
# MT25044 - Part D: Throughput vs Message Size Plot (All Thread Counts)
# This script plots throughput (Gbps) against message size for all three implementations
# with 4 subplots for thread counts 1, 2, 4, and 8

import matplotlib
matplotlib.use('Agg')  # Use non-interactive backend
import matplotlib.pyplot as plt
import numpy as np
import csv
import os

def get_data_from_csv(filename, target_threads):
    sizes = []
    throughputs = []
    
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
                        tput = float(row['Throughput_Gbps'])
                        data_points.append((size, tput))
                except (ValueError, KeyError):
                    continue
            
            # Sort by message size
            data_points.sort(key=lambda x: x[0])
            
            # Unzip into lists
            if data_points:
                sizes = [x[0] for x in data_points]
                throughputs = [x[1] for x in data_points]
                
    except Exception as e:
        print(f"Error reading {filename}: {e}")
        
    return sizes, throughputs

# CSV files from Part C
file_a1 = "MT25044_PartC_Results_TwoCopy.csv"
file_a2 = "MT25044_PartC_Results_OneCopy.csv"
file_a3 = "MT25044_PartC_Results_ZeroCopy.csv"

# Thread counts to plot
thread_counts = [1, 2, 4, 8]

# Create figure with 2x2 subplots
fig, axes = plt.subplots(2, 2, figsize=(14, 10))
fig.suptitle('Network I/O Throughput vs Message Size (All Thread Counts)\nMT25044 - GRS PA02', 
             fontsize=16, fontweight='bold', y=0.995)

# Flatten axes for easier iteration
axes = axes.flatten()

for idx, thread_count in enumerate(thread_counts):
    ax = axes[idx]
    
    # Get data for this thread count
    sizes_a1, throughput_twocopy = get_data_from_csv(file_a1, thread_count)
    sizes_a2, throughput_onecopy = get_data_from_csv(file_a2, thread_count)
    sizes_a3, throughput_zerocopy = get_data_from_csv(file_a3, thread_count)
    
    # Convert sizes to KB
    if sizes_a1:
        message_sizes_kb = [s/1024 for s in sizes_a1]
    elif sizes_a2:
        message_sizes_kb = [s/1024 for s in sizes_a2]
    elif sizes_a3:
        message_sizes_kb = [s/1024 for s in sizes_a3]
    else:
        message_sizes_kb = []
    
    # Plot data
    if message_sizes_kb and throughput_twocopy:
        ax.plot(message_sizes_kb, throughput_twocopy, marker='o', linewidth=2, 
                markersize=6, label='Two-Copy (send/recv)', color='#e74c3c')
    if message_sizes_kb and throughput_onecopy:
        ax.plot(message_sizes_kb, throughput_onecopy, marker='s', linewidth=2, 
                markersize=6, label='One-Copy (sendmsg/iovec)', color='#3498db')
    if message_sizes_kb and throughput_zerocopy:
        ax.plot(message_sizes_kb, throughput_zerocopy, marker='^', linewidth=2, 
                markersize=6, label='Zero-Copy (MSG_ZEROCOPY)', color='#2ecc71')
    
    # Customize subplot
    ax.set_xlabel('Message Size (KB)', fontsize=10, fontweight='bold')
    ax.set_ylabel('Throughput (Gbps)', fontsize=10, fontweight='bold')
    ax.set_title(f'Thread Count: {thread_count}', fontsize=12, fontweight='bold', pad=10)
    ax.legend(loc='upper left', fontsize=8, framealpha=0.9)
    ax.grid(True, alpha=0.3, linestyle='--')
    ax.set_xscale('log', base=2)

# Tight layout
plt.tight_layout()

# Save plot
output_file = 'MT25044_PartD_Throughput_Plot.png'
plt.savefig(output_file, dpi=300, bbox_inches='tight')
print(f"Plot saved as: {output_file}")

# plt.show()
